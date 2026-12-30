#include "Renderer/Mesh.h"

#include "Renderer/MeshOrder.h"

#include <array>
#include <cstddef>
#include <format>
#include <utility>
#include <vector>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    std::span<const D3D12_INPUT_ELEMENT_DESC> Mesh::GetInputLayout(MeshDetail detail) noexcept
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

        // The first element is the position, which is all that a shape has.
        static_assert(offsetof(Vertex, position) == 0);

        return detail == MeshDetail::Full ? std::span(InputLayout) : std::span(InputLayout).first(1);
    }

    std::expected<Mesh, std::string> Mesh::Create(ResourceUploader& uploader, const MeshData& data, std::string_view name)
    {
        const MeshData full = SortMesh(data);
        const MeshShape shape = CollectShape(data);

        // All of these numbers have 4 bytes, so the parts can follow each other without gaps.
        const std::array parts{
            std::as_bytes(std::span(full.vertices)),
            std::as_bytes(std::span(full.indices)),
            std::as_bytes(std::span(shape.positions)),
            std::as_bytes(std::span(shape.indices)),
        };
        std::vector<std::byte> content;
        for (const std::span<const std::byte> part : parts)
            content.append_range(part);
        std::expected<ComPtr<D3D12MA::Allocation>, std::string> buffer =
            uploader.CreateBuffer(content, std::format("Triangles of {}", name));
        if (!buffer.has_value())
            return std::unexpected(buffer.error());

        D3D12_GPU_VIRTUAL_ADDRESS address = (*buffer)->GetResource()->GetGPUVirtualAddress();
        const auto takeTriangles =
            [&address](std::span<const std::byte> vertices, std::size_t vertexSize, std::span<const std::byte> indices)
        {
            const Triangles triangles{
                .vertices = {.BufferLocation = address,
                             .SizeInBytes = static_cast<UINT>(vertices.size()),
                             .StrideInBytes = static_cast<UINT>(vertexSize)},
                .indices = {.BufferLocation = address + vertices.size(),
                            .SizeInBytes = static_cast<UINT>(indices.size()),
                            .Format = DXGI_FORMAT_R32_UINT},
                .indexCount = static_cast<UINT>(indices.size() / sizeof(std::uint32_t)),
            };
            address += vertices.size() + indices.size();

            return triangles;
        };
        const Triangles fullTriangles = takeTriangles(parts[0], sizeof(Vertex), parts[1]);
        const Triangles shapeTriangles = takeTriangles(parts[2], sizeof(glm::vec3), parts[3]);

        return Mesh(std::move(*buffer), fullTriangles, shapeTriangles);
    }

    Mesh::Mesh(ComPtr<D3D12MA::Allocation> buffer, const Triangles& full, const Triangles& shape) noexcept
        : m_buffer(std::move(buffer))
        , m_full(full)
        , m_shape(shape)
    {}

    void Mesh::Draw(ID3D12GraphicsCommandList* commandList, MeshDetail detail, UINT instanceCount) const
    {
        const Triangles& triangles = detail == MeshDetail::Full ? m_full : m_shape;
        commandList->IASetVertexBuffers(0, 1, &triangles.vertices);
        commandList->IASetIndexBuffer(&triangles.indices);
        commandList->DrawIndexedInstanced(triangles.indexCount, instanceCount, 0, 0, 0);
    }
}
