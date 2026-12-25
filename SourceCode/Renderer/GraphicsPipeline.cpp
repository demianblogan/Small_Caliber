#include "Renderer/GraphicsPipeline.h"

#include "Core/Files/BinaryFile.h"
#include "Platform/ExecutableDirectory.h"
#include "Renderer/DirectXError.h"

#include <directx/d3dx12_core.h>
#include <directx/d3dx12_root_signature.h>

#include <cstddef>
#include <filesystem>
#include <format>
#include <utility>
#include <vector>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    namespace
    {
        using Bytecode = std::vector<std::byte>;

        // CMake/Shaders.cmake compiles the shaders and puts them next to the game.
        std::expected<Bytecode, std::string> LoadShader(std::string_view shaderName, std::string_view stage)
        {
            const std::filesystem::path fileName = std::format("{}.{}.cso", shaderName, stage);

            return Core::ReadBinaryFile(Platform::GetExecutableDirectory() / "Shaders" / fileName);
        }

        // A root signature is the list of parameters of the shaders, like the one of a function.
        std::expected<ComPtr<ID3D12RootSignature>, std::string> CreateRootSignature(ID3D12Device* device)
        {
            // No parameters yet.
            const CD3DX12_VERSIONED_ROOT_SIGNATURE_DESC description(D3D12_DEFAULT);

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

    std::expected<GraphicsPipeline, std::string> GraphicsPipeline::Create(ID3D12Device* device, std::string_view shaderName,
                                                                          DXGI_FORMAT renderTargetFormat)
    {
        const std::expected<Bytecode, std::string> vertexShader = LoadShader(shaderName, "Vertex");
        if (!vertexShader.has_value())
            return std::unexpected(vertexShader.error());

        const std::expected<Bytecode, std::string> pixelShader = LoadShader(shaderName, "Pixel");
        if (!pixelShader.has_value())
            return std::unexpected(pixelShader.error());

        std::expected<ComPtr<ID3D12RootSignature>, std::string> rootSignature = CreateRootSignature(device);
        if (!rootSignature.has_value())
            return std::unexpected(rootSignature.error());

        // Triangles seen from behind are not drawn. A front side is counter-clockwise, as in glTF; Direct3D expects the
        // opposite by default.
        CD3DX12_RASTERIZER_DESC rasterizer(D3D12_DEFAULT);
        rasterizer.FrontCounterClockwise = TRUE;

        // TODO(Renderer): the depth test, together with the depth buffer.
        CD3DX12_DEPTH_STENCIL_DESC depthStencil(D3D12_DEFAULT);
        depthStencil.DepthEnable = FALSE;

        const D3D12_GRAPHICS_PIPELINE_STATE_DESC description{
            .pRootSignature = rootSignature->Get(),
            .VS = {.pShaderBytecode = vertexShader->data(), .BytecodeLength = vertexShader->size()},
            .PS = {.pShaderBytecode = pixelShader->data(), .BytecodeLength = pixelShader->size()},
            .BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT), // The new color replaces the old one
            .SampleMask = D3D12_DEFAULT_SAMPLE_MASK,
            .RasterizerState = rasterizer,
            .DepthStencilState = depthStencil,
            .PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
            .NumRenderTargets = 1,
            .RTVFormats = {renderTargetFormat},
            .SampleDesc = {.Count = 1, .Quality = 0},
        };

        ComPtr<ID3D12PipelineState> pipelineState;
        const HRESULT result = device->CreateGraphicsPipelineState(&description, IID_PPV_ARGS(&pipelineState));
        if (FAILED(result))
            return std::unexpected(
                std::format("{} for the shader {}", DescribeFailure("CreateGraphicsPipelineState", result), shaderName));

        // The names are ASCII, so every letter can be widened by itself.
        const std::wstring name(shaderName.begin(), shaderName.end());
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
}
