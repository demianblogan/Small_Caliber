#include "Renderer/GraphicsPipeline.h"

#include "Renderer/CompiledShader.h"
#include "Renderer/DirectXError.h"

#include <directx/d3dx12_core.h>
#include <directx/d3dx12_root_signature.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <utility>
#include <vector>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    namespace
    {
        using Bytecode = std::vector<std::byte>;

        // The parameters of the shaders.
        enum class RootParameter : UINT
        {
            Draw,      // Register b0 in HLSL: a batch of meshes or a pass over the whole picture
            Camera,    // b1
            Sun,       // b2
            Sky,       // b3
            Occlusion, // b4
            Ground,    // b5
            Instances, // t0
            Count,
        };

        // Root constants are counted in values of 32 bits.
        template <typename Constants>
        constexpr UINT ValueCount = sizeof(Constants) / sizeof(UINT);

        // The place for b0 is as large as the largest struct that goes there.
        constexpr UINT MaxDrawValueCount =
            std::max({ValueCount<BatchConstants>, ValueCount<TapeConstants>, ValueCount<ShadowTilesConstants>,
                      ValueCount<AmbientOcclusionConstants>, ValueCount<AmbientOcclusionBlurConstants>,
                      ValueCount<TemporalAntiAliasingConstants>, ValueCount<GlowConstants>, ValueCount<SoftEffectsConstants>,
                      ValueCount<BloomBlurConstants>, ValueCount<ToneMappingConstants>});

        // Direct3D allows no more in one root signature. An address counts as two values: sky, ground and instances.
        constexpr UINT AddressCount = 3;
        static_assert(MaxDrawValueCount + ValueCount<CameraConstants> + ValueCount<SunConstants> +
                          ValueCount<OcclusionConstants> + 2 * AddressCount <=
                      D3D12_MAX_ROOT_COST);

        template <typename Constants>
        void SetRootConstants(ID3D12GraphicsCommandList* commandList, RootParameter parameter, const Constants& constants)
        {
            commandList->SetGraphicsRoot32BitConstants(std::to_underlying(parameter), ValueCount<Constants>, &constants, 0);
        }

        // A root signature is the list of parameters of the shaders, like the one of a function.
        std::expected<ComPtr<ID3D12RootSignature>, std::string> CreateRootSignature(ID3D12Device* device)
        {
            // Root constants are written right into the command list: the simplest way for a few numbers that change often.
            constexpr UINT DrawIndex = std::to_underlying(RootParameter::Draw);
            constexpr UINT CameraIndex = std::to_underlying(RootParameter::Camera);
            constexpr UINT SunIndex = std::to_underlying(RootParameter::Sun);
            constexpr UINT SkyIndex = std::to_underlying(RootParameter::Sky);
            constexpr UINT OcclusionIndex = std::to_underlying(RootParameter::Occlusion);
            constexpr UINT GroundIndex = std::to_underlying(RootParameter::Ground);
            constexpr UINT InstancesIndex = std::to_underlying(RootParameter::Instances);
            std::array<CD3DX12_ROOT_PARAMETER1, std::to_underlying(RootParameter::Count)> parameters;
            parameters[DrawIndex].InitAsConstants(MaxDrawValueCount, 0);
            parameters[CameraIndex].InitAsConstants(ValueCount<CameraConstants>, 1);
            parameters[SunIndex].InitAsConstants(ValueCount<SunConstants>, 2);
            parameters[OcclusionIndex].InitAsConstants(ValueCount<OcclusionConstants>, 4);

            // A buffer needs only its address. It is written before the card starts with the frame.
            parameters[SkyIndex].InitAsConstantBufferView(3, 0, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);
            parameters[GroundIndex].InitAsConstantBufferView(5, 0,
                                                             D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);
            parameters[InstancesIndex].InitAsShaderResourceView(0, 0,
                                                                D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);

            // How textures are read. Anisotropic: a surface seen at a flat angle stays sharp.
            constexpr UINT MaxAnisotropy = 8;
            const CD3DX12_STATIC_SAMPLER_DESC surfaceSampler(0, D3D12_FILTER_ANISOTROPIC, D3D12_TEXTURE_ADDRESS_MODE_WRAP,
                                                             D3D12_TEXTURE_ADDRESS_MODE_WRAP, D3D12_TEXTURE_ADDRESS_MODE_WRAP,
                                                             0.0f, MaxAnisotropy);

            // How the shadow map is read: it answers which part of a point is not farther from the sun than what the sun
            // sees there. Depth is reversed. Outside of the map is the farthest depth, so there is no shadow.
            const CD3DX12_STATIC_SAMPLER_DESC shadowSampler(
                1, D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_BORDER,
                D3D12_TEXTURE_ADDRESS_MODE_BORDER, D3D12_TEXTURE_ADDRESS_MODE_BORDER, 0.0f, 0,
                D3D12_COMPARISON_FUNC_GREATER_EQUAL, D3D12_STATIC_BORDER_COLOR_OPAQUE_BLACK);

            // For reading between the pixels of a picture.
            const CD3DX12_STATIC_SAMPLER_DESC pictureSampler(
                2, D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
                D3D12_TEXTURE_ADDRESS_MODE_CLAMP);
            const std::array samplers{surfaceSampler, shadowSampler, pictureSampler};

            // The flags allow vertex buffers and let the shaders take resources from the descriptor heap by index.
            const CD3DX12_VERSIONED_ROOT_SIGNATURE_DESC description(
                static_cast<UINT>(parameters.size()), parameters.data(), static_cast<UINT>(samplers.size()), samplers.data(),
                D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT |
                    D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED);

            ComPtr<ID3DBlob> serialized;
            ComPtr<ID3DBlob> error;
            HRESULT result = D3D12SerializeVersionedRootSignature(&description, &serialized, &error);
            if (FAILED(result))
                return std::unexpected(DescribeFailure("D3D12SerializeVersionedRootSignature", result));

            ComPtr<ID3D12RootSignature> rootSignature;
            result = device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(),
                                                 IID_PPV_ARGS(&rootSignature));
            if (FAILED(result))
                return std::unexpected(DescribeFailure("CreateRootSignature", result));

            return rootSignature;
        }
    }

    std::expected<GraphicsPipeline, std::string> GraphicsPipeline::Create(ID3D12Device* device,
                                                                          const GraphicsPipelineDescription& description)
    {
        const std::expected<Bytecode, std::string> vertexShader = LoadCompiledShader(description.shaderName, "Vertex");
        if (!vertexShader.has_value())
            return std::unexpected(vertexShader.error());

        // Stays empty if only the depth is drawn.
        const bool hasColors = description.renderTargetFormat != DXGI_FORMAT_UNKNOWN;
        Bytecode pixelShader;
        if (hasColors)
        {
            std::expected<Bytecode, std::string> loaded = LoadCompiledShader(description.shaderName, "Pixel");
            if (!loaded.has_value())
                return std::unexpected(loaded.error());

            pixelShader = std::move(*loaded);
        }

        std::expected<ComPtr<ID3D12RootSignature>, std::string> rootSignature = CreateRootSignature(device);
        if (!rootSignature.has_value())
            return std::unexpected(rootSignature.error());

        // Triangles seen from behind are not drawn. A front side is counter-clockwise, as in glTF; Direct3D expects
        // the opposite by default.
        CD3DX12_RASTERIZER_DESC rasterizer(D3D12_DEFAULT);
        rasterizer.FrontCounterClockwise = TRUE;

        // Only what is nearer than the surface drawn before is drawn. Depth is reversed: nearer means greater.
        CD3DX12_DEPTH_STENCIL_DESC depthStencil(D3D12_DEFAULT);
        depthStencil.DepthFunc = D3D12_COMPARISON_FUNC_GREATER;
        depthStencil.DepthEnable = description.depthFormat != DXGI_FORMAT_UNKNOWN ? TRUE : FALSE;
        if (description.isDepthKnown)
            depthStencil.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        if (description.isTransparent || description.isGlowing || description.isDepthKnown)
            depthStencil.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;

        // By default the new color replaces the old one.
        CD3DX12_BLEND_DESC blend(D3D12_DEFAULT);
        if (description.isTransparent)
        {
            blend.RenderTarget[0].BlendEnable = TRUE;
            blend.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
            blend.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        }
        if (description.isGlowing)
        {
            blend.RenderTarget[0].BlendEnable = TRUE;
            blend.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
            blend.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        }
        if (description.isTransparent || description.isGlowing)
        {
            // The target keeps how much it hides in the end, for the soft effects.
            blend.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
            blend.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
        }
        if (description.hasCoverageByChannel)
        {
            blend.RenderTarget[0].BlendEnable = TRUE;
            blend.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC1_COLOR;
            blend.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC1_COLOR;
            blend.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_SRC1_ALPHA;
            blend.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC1_ALPHA;
        }

        const D3D12_GRAPHICS_PIPELINE_STATE_DESC stateDescription{
            .pRootSignature = rootSignature->Get(),
            .VS = {.pShaderBytecode = vertexShader->data(), .BytecodeLength = vertexShader->size()},
            .PS = {.pShaderBytecode = pixelShader.data(), .BytecodeLength = pixelShader.size()},
            .BlendState = blend,
            .SampleMask = D3D12_DEFAULT_SAMPLE_MASK,
            .RasterizerState = rasterizer,
            .DepthStencilState = depthStencil,
            .InputLayout = {.pInputElementDescs = description.inputLayout.data(),
                            .NumElements = static_cast<UINT>(description.inputLayout.size())},
            .PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
            .NumRenderTargets = hasColors ? 1u : 0u,
            .RTVFormats = {description.renderTargetFormat},
            .DSVFormat = description.depthFormat,
            .SampleDesc = {.Count = 1, .Quality = 0},
        };

        ComPtr<ID3D12PipelineState> pipelineState;
        const HRESULT result = device->CreateGraphicsPipelineState(&stateDescription, IID_PPV_ARGS(&pipelineState));
        if (FAILED(result))
            return std::unexpected(std::format("{} for the shader {}", DescribeFailure("CreateGraphicsPipelineState", result),
                                               description.shaderName));

        // The names are ASCII, so every letter can be widened by itself.
        const std::wstring name(description.shaderName.begin(), description.shaderName.end());
        (*rootSignature)->SetName(std::format(L"Root signature of {}", name).c_str());
        pipelineState->SetName(std::format(L"Pipeline of {}", name).c_str());

        return GraphicsPipeline(std::move(*rootSignature), std::move(pipelineState));
    }

    GraphicsPipeline::GraphicsPipeline(ComPtr<ID3D12RootSignature> rootSignature,
                                       ComPtr<ID3D12PipelineState> pipelineState) noexcept
        : m_rootSignature(std::move(rootSignature))
        , m_pipelineState(std::move(pipelineState))
    {}

    void GraphicsPipeline::Bind(ID3D12GraphicsCommandList* commandList) const
    {
        commandList->SetGraphicsRootSignature(m_rootSignature.Get());
        commandList->SetPipelineState(m_pipelineState.Get());
        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const BatchConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const CameraConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Camera, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const SunConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Sun, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const OcclusionConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Occlusion, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const TapeConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const ShadowTilesConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const AmbientOcclusionConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const AmbientOcclusionBlurConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const TemporalAntiAliasingConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const TrackMapConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const GlowConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const SoftEffectsConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const BloomBlurConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetConstants(ID3D12GraphicsCommandList* commandList, const ToneMappingConstants& constants)
    {
        SetRootConstants(commandList, RootParameter::Draw, constants);
    }

    void GraphicsPipeline::SetSky(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS address)
    {
        commandList->SetGraphicsRootConstantBufferView(std::to_underlying(RootParameter::Sky), address);
    }

    void GraphicsPipeline::SetGround(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS address)
    {
        commandList->SetGraphicsRootConstantBufferView(std::to_underlying(RootParameter::Ground), address);
    }

    void GraphicsPipeline::SetInstances(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS address)
    {
        commandList->SetGraphicsRootShaderResourceView(std::to_underlying(RootParameter::Instances), address);
    }
}
