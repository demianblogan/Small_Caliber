#include "Renderer/Grass.h"

#include "Renderer/GrassData.h"

#include <cstdint>
#include <span>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    std::expected<Grass, std::string> Grass::Create(ResourceUploader& uploader, const GroundLayout& ground)
    {
        const std::vector<std::uint16_t> indices = CreateGrassIndices();
        std::expected<ComPtr<D3D12MA::Allocation>, std::string> indexBuffer =
            uploader.CreateBuffer(std::as_bytes(std::span(indices)), "Indices of the grass");
        if (!indexBuffer.has_value())
            return std::unexpected(indexBuffer.error());

        return Grass(std::move(*indexBuffer), static_cast<UINT>(indices.size()), FindGrassTiles(ground.map, ground.mapSize));
    }

    Grass::Grass(ComPtr<D3D12MA::Allocation> indexBuffer, UINT indexCount, std::vector<glm::ivec2> tiles) noexcept
        : m_indexBuffer(std::move(indexBuffer))
        , m_indexBufferView{
              .BufferLocation = m_indexBuffer->GetResource()->GetGPUVirtualAddress(),
              .SizeInBytes = static_cast<UINT>(indexCount * sizeof(std::uint16_t)),
              .Format = DXGI_FORMAT_R16_UINT,
          }
        , m_indexCount(indexCount)
        , m_tiles(std::move(tiles))
    {}

    void Grass::FindTiles(const ImageData& map, glm::vec2 mapSize)
    {
        m_tiles = FindGrassTiles(
            TextureData{.levels = {TextureLevel{.width = map.width, .height = map.height, .bytes = map.pixels}}}, mapSize);
    }

    void Grass::SelectNone() noexcept
    {
        m_seenTiles.clear();
    }

    void Grass::SelectTiles(const glm::mat4& viewProjection)
    {
        SelectSeenTiles(m_tiles, viewProjection, m_seenTiles);
    }

    const std::vector<glm::ivec2>& Grass::GetSeenTiles() const noexcept
    {
        return m_seenTiles;
    }

    void Grass::Draw(ID3D12GraphicsCommandList* commandList) const
    {
        commandList->IASetIndexBuffer(&m_indexBufferView);
        commandList->DrawIndexedInstanced(m_indexCount, static_cast<UINT>(m_seenTiles.size()), 0, 0, 0);
    }
}
