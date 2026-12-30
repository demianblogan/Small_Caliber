#include "Renderer/GrassPlants.h"

#include "Renderer/CompiledShader.h"
#include "Renderer/DirectXError.h"
#include "Renderer/GrassData.h"

#include <directx/d3dx12_barriers.h>
#include <directx/d3dx12_core.h>
#include <directx/d3dx12_root_signature.h>

#include <array>
#include <cassert>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // The size of the struct GrassPlant in GrassPlant.hlsli.
        constexpr UINT64 BytesPerPlant = 64;

        // The parameters of the shader.
        enum class RootParameter : UINT
        {
            Ground, // Register b5 in HLSL
            Tiles,  // t0
            Plants, // u0
            Count,
        };

        std::expected<ComPtr<ID3D12RootSignature>, std::string> CreateRootSignature(ID3D12Device* device)
        {
            std::array<CD3DX12_ROOT_PARAMETER1, std::to_underlying(RootParameter::Count)> parameters;
            parameters[std::to_underlying(RootParameter::Ground)].InitAsConstantBufferView(
                5, 0, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);
            parameters[std::to_underlying(RootParameter::Tiles)].InitAsShaderResourceView(
                0, 0, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);
            parameters[std::to_underlying(RootParameter::Plants)].InitAsUnorderedAccessView(0);

            // The same as those of GraphicsPipeline with these numbers, as far as SampleLevel() can see it.
            const std::array samplers{
                CD3DX12_STATIC_SAMPLER_DESC(0, D3D12_FILTER_MIN_MAG_MIP_LINEAR),
                CD3DX12_STATIC_SAMPLER_DESC(2, D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
                                            D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP),
            };
            const CD3DX12_VERSIONED_ROOT_SIGNATURE_DESC description(
                static_cast<UINT>(parameters.size()), parameters.data(), static_cast<UINT>(samplers.size()), samplers.data(),
                D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED);

            ComPtr<ID3DBlob> serialized;
            ComPtr<ID3DBlob> error;
            HRESULT result = D3D12SerializeVersionedRootSignature(&description, &serialized, &error);
            if (FAILED(result))
                return std::unexpected(DescribeFailure("D3D12SerializeVersionedRootSignature for the grass", result));

            ComPtr<ID3D12RootSignature> rootSignature;
            result = device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(),
                                                 IID_PPV_ARGS(&rootSignature));
            if (FAILED(result))
                return std::unexpected(DescribeFailure("CreateRootSignature for the grass", result));

            rootSignature->SetName(L"Root signature of GrassPlants");

            return rootSignature;
        }
    }

    std::expected<GrassPlants, std::string> GrassPlants::Create(ID3D12Device* device)
    {
        const auto shader = LoadCompiledShader("GrassPlants", "Compute");
        if (!shader.has_value())
            return std::unexpected(shader.error());

        std::expected<ComPtr<ID3D12RootSignature>, std::string> rootSignature = CreateRootSignature(device);
        if (!rootSignature.has_value())
            return std::unexpected(rootSignature.error());

        const D3D12_COMPUTE_PIPELINE_STATE_DESC description{
            .pRootSignature = rootSignature->Get(),
            .CS = {.pShaderBytecode = shader->data(), .BytecodeLength = shader->size()},
        };
        ComPtr<ID3D12PipelineState> pipelineState;
        const HRESULT result = device->CreateComputePipelineState(&description, IID_PPV_ARGS(&pipelineState));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateComputePipelineState for the grass", result));

        pipelineState->SetName(L"Pipeline of GrassPlants");

        return GrassPlants(std::move(*rootSignature), std::move(pipelineState));
    }

    GrassPlants::GrassPlants(ComPtr<ID3D12RootSignature> rootSignature, ComPtr<ID3D12PipelineState> pipelineState) noexcept
        : m_rootSignature(std::move(rootSignature))
        , m_pipelineState(std::move(pipelineState))
    {}

    bool GrassPlants::HasRoomFor(std::uint32_t tileCount) const noexcept
    {
        return tileCount <= m_capacity;
    }

    std::expected<void, std::string> GrassPlants::Grow(const Device& device, std::uint32_t tileCount)
    {
        // A little more than needed: the number of the seen tiles changes while the camera moves.
        const std::uint32_t capacity = tileCount + tileCount / 2;
        const D3D12MA::CALLOCATION_DESC allocationDescription(D3D12_HEAP_TYPE_DEFAULT);
        const CD3DX12_RESOURCE_DESC description = CD3DX12_RESOURCE_DESC::Buffer(
            UINT64{capacity} * PlantsPerTile * BytesPerPlant, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);

        ComPtr<D3D12MA::Allocation> buffer;
        const HRESULT result = device.GetAllocator()->CreateResource(
            &allocationDescription, &description, D3D12_RESOURCE_STATE_COMMON, nullptr, &buffer, IID_NULL, nullptr);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateResource for the plants of the grass", result));

        buffer->GetResource()->SetName(L"Plants of the grass");
        m_buffer = std::move(buffer);
        m_capacity = capacity;

        return {};
    }

    void GrassPlants::Calculate(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS tiles,
                                std::uint32_t tileCount, D3D12_GPU_VIRTUAL_ADDRESS ground) const
    {
        assert(tileCount > 0 && HasRoomFor(tileCount) && tileCount <= D3D12_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION);

        commandList->SetComputeRootSignature(m_rootSignature.Get());
        commandList->SetPipelineState(m_pipelineState.Get());
        commandList->SetComputeRootConstantBufferView(std::to_underlying(RootParameter::Ground), ground);
        commandList->SetComputeRootShaderResourceView(std::to_underlying(RootParameter::Tiles), tiles);
        commandList->SetComputeRootUnorderedAccessView(std::to_underlying(RootParameter::Plants), GetAddress());
        commandList->Dispatch(tileCount, 1, 1); // One group for every tile

        // At the start of every frame a buffer is in the common state again, and the first use changes it by itself.
        // Only vertex shaders read the plants, but the parameter of GraphicsPipeline is open to all shaders.
        const auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            m_buffer->GetResource(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
        commandList->ResourceBarrier(1, &barrier);
    }

    D3D12_GPU_VIRTUAL_ADDRESS GrassPlants::GetAddress() const noexcept
    {
        return m_buffer != nullptr ? m_buffer->GetResource()->GetGPUVirtualAddress() : 0;
    }
}
