#pragma once

#include "Renderer/MeshData.h"
#include "Renderer/TextureData.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    // A part of a model that can move by itself: the hull, the turret, a wheel. It moves together with its parent.
    struct ModelNode
    {
        std::string name;
        std::optional<std::size_t> parent; // Stands earlier in the list

        // Takes a point of the node to its place in the parent.
        glm::mat4 transform{1.0f};

        // Several nodes can show the same mesh, for example wheels.
        std::optional<std::size_t> mesh;
    };

    // A model in ordinary memory, before it goes to the video card. All of its parts share three textures; what is in them
    // is described in Documentation/ART_DIRECTION.md.
    struct ModelData
    {
        std::vector<ModelNode> nodes;
        std::vector<MeshData> meshes;
        TextureData colorTexture;
        TextureData surfaceTexture;
        TextureData normalTexture;
    };

    // A box along the axes, in meters.
    struct Bounds
    {
        glm::vec3 lowest{0.0f};
        glm::vec3 highest{0.0f};
    };

    // Of all parts of the model as they are in the file.
    [[nodiscard]] Bounds CalculateBounds(const ModelData& model);

    // Reads the content of a .glb file that a script in Tools/Blender has made. The textures inside are either PNG pictures,
    // as in the repository, or compressed by Tools/AssetCompressor, as next to the game.
    [[nodiscard]] std::expected<ModelData, std::string> ParseModel(std::span<const std::byte> file);

    // The same for a file on the disk. A message names it.
    [[nodiscard]] std::expected<ModelData, std::string> LoadModel(const std::filesystem::path& path);
}
