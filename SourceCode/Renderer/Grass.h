#pragma once

#include "Renderer/GroundData.h"
#include "Renderer/ResourceUploader.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include <expected>
#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    // The grass and the flowers of the meadow. GrassPlants calculates how they look.
    class Grass
    {
    public:
        // The grass may be drawn after Finish() of the uploader.
        [[nodiscard]] static std::expected<Grass, std::string> Create(ResourceUploader& uploader, const GroundLayout& ground);

        // After the map of the ground was changed: on bare ground no grass is drawn.
        void FindTiles(const ImageData& map, glm::vec2 mapSize);

        // Finds the tiles that this camera sees, for GrassPlants.
        void SelectTiles(const glm::mat4& viewProjection);

        // Instead of it, for a flat meadow: nothing is drawn.
        void SelectNone() noexcept;
        [[nodiscard]] const std::vector<glm::ivec2>& GetSeenTiles() const noexcept;

        // Draws the seen tiles. The pipeline, the constants and the plants must be bound, those in the place of the instances.
        void Draw(ID3D12GraphicsCommandList* commandList) const;

    private:
        Grass(Microsoft::WRL::ComPtr<D3D12MA::Allocation> indexBuffer, UINT indexCount,
              std::vector<glm::ivec2> tiles) noexcept;

        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_indexBuffer;
        D3D12_INDEX_BUFFER_VIEW m_indexBufferView;
        UINT m_indexCount;
        std::vector<glm::ivec2> m_tiles;
        std::vector<glm::ivec2> m_seenTiles;
    };
}
