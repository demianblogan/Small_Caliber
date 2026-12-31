#include "Renderer/WaterSurface.h"

#include "Renderer/CompiledShader.h"
#include "Renderer/DirectXError.h"

#include <directx/d3dx12_barriers.h>
#include <directx/d3dx12_core.h>
#include <directx/d3dx12_root_signature.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // The same numbers are in WaterNet.hlsli. The net covers 67 x 41 m, more than the camera sees.
        constexpr glm::ivec2 CellCount(832, 512);
        constexpr float CellSize = 0.08f; // In meters
        constexpr int GroupSize = 8;

        constexpr D3D12_RESOURCE_STATES ReadState = D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE;
        constexpr D3D12_RESOURCE_STATES WriteState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;

        // A twin of the struct with the same name in WaterSurface.hlsl.
        struct StepConstants
        {
            // Places in the descriptor heap.
            std::uint32_t previousTexture = 0;
            std::uint32_t nextTexture = 0;

            std::uint32_t firstPush = 0;
            std::uint32_t pushCount = 0;
            glm::ivec2 firstCell{0};
            glm::ivec2 previousFirstCell{0};
            std::uint32_t isErased = 0;
        };

        // The parameters of the shader.
        enum class RootParameter : UINT
        {
            Step,   // Register b0 in HLSL
            Ground, // b5
            Pushes, // t0
            Count,
        };

        std::expected<ComPtr<ID3D12RootSignature>, std::string> CreateRootSignature(ID3D12Device* device)
        {
            std::array<CD3DX12_ROOT_PARAMETER1, std::to_underlying(RootParameter::Count)> parameters;
            parameters[std::to_underlying(RootParameter::Step)].InitAsConstants(sizeof(StepConstants) / sizeof(std::uint32_t),
                                                                                0);
            parameters[std::to_underlying(RootParameter::Ground)].InitAsConstantBufferView(
                5, 0, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);
            parameters[std::to_underlying(RootParameter::Pushes)].InitAsShaderResourceView(
                0, 0, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);

            // The same as that of GraphicsPipeline with this number.
            const CD3DX12_STATIC_SAMPLER_DESC sampler(2, D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT,
                                                      D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
                                                      D3D12_TEXTURE_ADDRESS_MODE_CLAMP);
            const CD3DX12_VERSIONED_ROOT_SIGNATURE_DESC description(
                static_cast<UINT>(parameters.size()), parameters.data(), 1, &sampler,
                D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED);

            ComPtr<ID3DBlob> serialized;
            ComPtr<ID3DBlob> error;
            HRESULT result = D3D12SerializeVersionedRootSignature(&description, &serialized, &error);
            if (FAILED(result))
                return std::unexpected(DescribeFailure("D3D12SerializeVersionedRootSignature for the water", result));

            ComPtr<ID3D12RootSignature> rootSignature;
            result = device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(),
                                                 IID_PPV_ARGS(&rootSignature));
            if (FAILED(result))
                return std::unexpected(DescribeFailure("CreateRootSignature for the water", result));

            rootSignature->SetName(L"Root signature of WaterSurface");

            return rootSignature;
        }

        std::expected<RenderTexture, std::string> CreateTexture(const Device& device, DescriptorHeap& descriptorHeap)
        {
            const RenderTextureDescription description{
                .size = Platform::WindowSize{.width = CellCount.x, .height = CellCount.y},
                .format = DXGI_FORMAT_R16G16B16A16_FLOAT,
                .isComputeOutput = true,
            };

            return RenderTexture::Create(device, descriptorHeap, description, "Waves of the water");
        }
    }

    std::expected<WaterSurface, std::string> WaterSurface::Create(const Device& device, DescriptorHeap& descriptorHeap)
    {
        const auto shader = LoadCompiledShader("WaterSurface", "Compute");
        if (!shader.has_value())
            return std::unexpected(shader.error());

        std::expected<ComPtr<ID3D12RootSignature>, std::string> rootSignature = CreateRootSignature(device.GetDevice());
        if (!rootSignature.has_value())
            return std::unexpected(rootSignature.error());

        const D3D12_COMPUTE_PIPELINE_STATE_DESC description{
            .pRootSignature = rootSignature->Get(),
            .CS = {.pShaderBytecode = shader->data(), .BytecodeLength = shader->size()},
        };
        ComPtr<ID3D12PipelineState> pipelineState;
        const HRESULT result = device.GetDevice()->CreateComputePipelineState(&description, IID_PPV_ARGS(&pipelineState));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateComputePipelineState for the water", result));

        pipelineState->SetName(L"Pipeline of WaterSurface");

        std::expected<RenderTexture, std::string> first = CreateTexture(device, descriptorHeap);
        if (!first.has_value())
            return std::unexpected(first.error());
        std::expected<RenderTexture, std::string> second = CreateTexture(device, descriptorHeap);
        if (!second.has_value())
            return std::unexpected(second.error());

        std::array<RenderTexture, 2> textures{std::move(*first), std::move(*second)};
        std::array<UINT, 2> outputIndices{};
        for (std::size_t index = 0; index < textures.size(); ++index)
        {
            outputIndices[index] = descriptorHeap.Allocate();
            device.GetDevice()->CreateUnorderedAccessView(textures[index].GetResource(), nullptr, nullptr,
                                                          descriptorHeap.GetCPUHandle(outputIndices[index]));
        }

        return WaterSurface(std::move(*rootSignature), std::move(pipelineState), std::move(textures), outputIndices);
    }

    WaterSurface::WaterSurface(ComPtr<ID3D12RootSignature> rootSignature, ComPtr<ID3D12PipelineState> pipelineState,
                               std::array<RenderTexture, 2> textures, std::array<UINT, 2> outputIndices) noexcept
        : m_rootSignature(std::move(rootSignature))
        , m_pipelineState(std::move(pipelineState))
        , m_textures(std::move(textures))
        , m_outputIndices(outputIndices)
    {}

    void WaterSurface::Erase() noexcept
    {
        m_isErased = true;
    }

    void WaterSurface::Prepare(glm::vec2 middle, std::uint32_t tickCount, std::span<const WaterPush> pushes)
    {
        // After so many ticks without a push no wave is seen any more, and the video card can rest.
        constexpr std::uint32_t CalmTickCount = 600;

        m_stepCount = 0;
        m_calmTickCount = pushes.empty() ? std::min(m_calmTickCount + tickCount, CalmTickCount) : 0;
        if (m_isErased)
            tickCount = std::max(tickCount, 1u); // The textures have no content yet, or an old one
        else if (m_calmTickCount == CalmTickCount)
            return;

        const std::uint32_t firstTick = tickCount - std::min(tickCount, static_cast<std::uint32_t>(MaxStepCount));
        auto next = std::ranges::lower_bound(pushes, firstTick, {}, &WaterPush::tick);
        for (std::uint32_t tick = firstTick; tick < tickCount; ++tick)
        {
            const auto end = std::ranges::upper_bound(next, pushes.end(), tick, {}, &WaterPush::tick);
            m_steps[m_stepCount++] = Step{.firstPush = static_cast<std::uint32_t>(next - pushes.begin()),
                                          .pushCount = static_cast<std::uint32_t>(end - next)};
            next = end;
        }
        if (m_stepCount == 0)
            return;

        m_previousFirstCell = m_firstCell;
        m_firstCell =
            glm::ivec2(static_cast<int>(std::floor(middle.x / CellSize)), static_cast<int>(std::floor(middle.y / CellSize))) -
            CellCount / 2;
        m_current = (m_current + m_stepCount) % m_textures.size();
    }

    UINT WaterSurface::GetDescriptorIndex() const
    {
        return m_textures[m_current].GetDescriptorIndex();
    }

    glm::ivec2 WaterSurface::GetFirstCell() const noexcept
    {
        return m_firstCell;
    }

    void WaterSurface::Calculate(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS pushes,
                                 D3D12_GPU_VIRTUAL_ADDRESS ground)
    {
        if (m_stepCount == 0)
            return;

        if (m_isNew)
            for (const RenderTexture& texture : m_textures)
            {
                // Its memory may have belonged to something else, and only this makes it usable.
                texture.Clear(commandList);
                const auto barrier =
                    CD3DX12_RESOURCE_BARRIER::Transition(texture.GetResource(), D3D12_RESOURCE_STATE_RENDER_TARGET, ReadState);
                commandList->ResourceBarrier(1, &barrier);
            }
        m_isNew = false;

        commandList->SetComputeRootSignature(m_rootSignature.Get());
        commandList->SetPipelineState(m_pipelineState.Get());
        commandList->SetComputeRootConstantBufferView(std::to_underlying(RootParameter::Ground), ground);
        commandList->SetComputeRootShaderResourceView(std::to_underlying(RootParameter::Pushes), pushes);

        // The last step writes the texture that the other shaders read.
        std::size_t previous = (m_current + m_stepCount) % m_textures.size();
        glm::ivec2 previousFirstCell = m_previousFirstCell;
        for (const Step& step : std::span(m_steps).first(m_stepCount))
        {
            const std::size_t next = 1 - previous;
            const StepConstants constants{
                .previousTexture = m_textures[previous].GetDescriptorIndex(),
                .nextTexture = m_outputIndices[next],
                .firstPush = step.firstPush,
                .pushCount = step.pushCount,
                .firstCell = m_firstCell,
                .previousFirstCell = previousFirstCell,
                .isErased = m_isErased ? 1u : 0u,
            };
            commandList->SetComputeRoot32BitConstants(std::to_underlying(RootParameter::Step),
                                                      sizeof(constants) / sizeof(std::uint32_t), &constants, 0);

            ID3D12Resource* const output = m_textures[next].GetResource();
            const auto toOutput = CD3DX12_RESOURCE_BARRIER::Transition(output, ReadState, WriteState);
            commandList->ResourceBarrier(1, &toOutput);
            commandList->Dispatch(CellCount.x / GroupSize, CellCount.y / GroupSize, 1);
            const auto toInput = CD3DX12_RESOURCE_BARRIER::Transition(output, WriteState, ReadState);
            commandList->ResourceBarrier(1, &toInput);

            m_isErased = false;
            previousFirstCell = m_firstCell;
            previous = next;
        }
        m_stepCount = 0;
    }
}
