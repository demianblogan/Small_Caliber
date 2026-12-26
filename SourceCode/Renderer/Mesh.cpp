#include "Renderer/Mesh.h"

#include <array>
#include <cstddef>
#include <format>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    std::span<const D3D12_INPUT_ELEMENT_DESC> Mesh::GetInputLayout() noexcept
    {
        static constexpr std::array InputLayout{
            D3D12_INPUT_ELEMENT_DESC{
                .SemanticName = "POSITION",
                .Format = DXGI_FORMAT_R32G32B32_FLOAT,
                .AlignedByteOffset = offsetof(Vertex, position),
            },
            D3D12_INPUT_ELEMENT_DESC{
                .SemanticName = "NORMAL",
                .Format = DXGI_FORMAT_R32G32B32_FLOAT,
                .AlignedByteOffset = offsetof(Vertex, normal),
            },
            D3D12_INPUT_ELEMENT_DESC{
                .SemanticName = "TANGENT",
                .Format = DXGI_FORMAT_R32G32B32A32_FLOAT,
                .AlignedByteOffset = offsetof(Vertex, tangent),
            },
            D3D12_INPUT_ELEMENT_DESC{
                .SemanticName = "TEXCOORD",
                .Format = DXGI_FORMAT_R32G32_FLOAT,
                .AlignedByteOffset = offsetof(Vertex, textureCoordinates),
            },
        };

        return InputLayout;
    }

    std::expected<Mesh, std::string> Mesh::Create(ResourceUploader& uploader, const MeshData& data, std::string_view name)
    {
        std::expected<ComPtr<D3D12MA::Allocation>, std::string> vertexBuffer =
            uploader.CreateBuffer(std::as_bytes(std::span(data.vertices)), std::format("Vertices of {}", name));
        if (!vertexBuffer.has_value())
            return std::unexpected(vertexBuffer.error());

        std::expected<ComPtr<D3D12MA::Allocation>, std::string> indexBuffer =
            uploader.CreateBuffer(std::as_bytes(std::span(data.indices)), std::format("Indices of {}", name));
        if (!indexBuffer.has_value())
            return std::unexpected(indexBuffer.error());

        return Mesh(std::move(*vertexBuffer), std::move(*indexBuffer), data);
    }

    Mesh::Mesh(ComPtr<D3D12MA::Allocation> vertexBuffer, ComPtr<D3D12MA::Allocation> indexBuffer,
               const MeshData& data) noexcept
        : m_vertexBuffer(std::move(vertexBuffer))
        , m_indexBuffer(std::move(indexBuffer))
        , m_vertexBufferView{
              .BufferLocation = m_vertexBuffer->GetResource()->GetGPUVirtualAddress(),
              .SizeInBytes = static_cast<UINT>(data.vertices.size() * sizeof(Vertex)),
              .StrideInBytes = sizeof(Vertex),
          }
        , m_indexBufferView{
              .BufferLocation = m_indexBuffer->GetResource()->GetGPUVirtualAddress(),
              .SizeInBytes = static_cast<UINT>(data.indices.size() * sizeof(std::uint32_t)),
              .Format = DXGI_FORMAT_R32_UINT,
          }
        , m_indexCount(static_cast<UINT>(data.indices.size()))
    {}

    void Mesh::Draw(ID3D12GraphicsCommandList* commandList, UINT instanceCount) const
    {
        commandList->IASetVertexBuffers(0, 1, &m_vertexBufferView);
        commandList->IASetIndexBuffer(&m_indexBufferView);
        commandList->DrawIndexedInstanced(m_indexCount, instanceCount, 0, 0, 0);
    }
}
