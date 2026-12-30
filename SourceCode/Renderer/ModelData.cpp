#include "Renderer/ModelData.h"

#include "Core/Files/BinaryFile.h"
#include "Core/Files/Path.h"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>
#include <glm/common.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <string_view>
#include <tuple>
#include <utility>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // Copies numbers from the file into one field of every vertex.
        template <typename Vector>
        bool ReadAttribute(const cgltf_primitive& primitive, cgltf_attribute_type type, std::span<Vertex> vertices,
                           Vector Vertex::* field)
        {
            const cgltf_accessor* accessor = cgltf_find_accessor(&primitive, type, 0);
            if (accessor == nullptr || accessor->count != vertices.size())
                return false;

            for (std::size_t index = 0; index < vertices.size(); ++index)
                if (cgltf_accessor_read_float(accessor, index, glm::value_ptr(vertices[index].*field), Vector::length()) == 0)
                    return false;

            return true;
        }

        // A mesh of glTF consists of primitives, one for each material. We have one material, so they become one mesh.
        std::expected<MeshData, std::string> ReadMesh(const cgltf_mesh& mesh)
        {
            MeshData data;
            for (const cgltf_primitive& primitive : std::span(mesh.primitives, mesh.primitives_count))
            {
                const cgltf_accessor* positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);
                if (primitive.type != cgltf_primitive_type_triangles || primitive.indices == nullptr || positions == nullptr)
                    return std::unexpected(std::format("The mesh {} does not consist of triangles", mesh.name));

                const std::size_t firstVertex = data.vertices.size();
                data.vertices.resize(firstVertex + positions->count);
                const std::span vertices = std::span(data.vertices).subspan(firstVertex);
                if (!ReadAttribute(primitive, cgltf_attribute_type_position, vertices, &Vertex::position) ||
                    !ReadAttribute(primitive, cgltf_attribute_type_normal, vertices, &Vertex::normal) ||
                    !ReadAttribute(primitive, cgltf_attribute_type_tangent, vertices, &Vertex::tangent) ||
                    !ReadAttribute(primitive, cgltf_attribute_type_texcoord, vertices, &Vertex::textureCoordinates))
                    return std::unexpected(
                        std::format("The mesh {} needs positions, normals, tangents and texture coordinates", mesh.name));

                for (std::size_t index = 0; index < primitive.indices->count; ++index)
                {
                    const std::size_t vertex = cgltf_accessor_read_index(primitive.indices, index);
                    if (vertex >= positions->count)
                        return std::unexpected(std::format("The mesh {} names a vertex that it does not have", mesh.name));

                    data.indices.push_back(static_cast<std::uint32_t>(firstVertex + vertex));
                }
            }

            return data;
        }

        std::expected<TextureData, std::string> ReadTexture(const cgltf_texture_view& view, std::string_view use,
                                                            ColorSpace colorSpace)
        {
            const cgltf_image* image = view.texture != nullptr ? view.texture->image : nullptr;
            if (image == nullptr || image->buffer_view == nullptr)
                return std::unexpected(std::format("The model has no texture inside for its {}", use));

            const std::uint8_t* bytes = cgltf_buffer_view_data(image->buffer_view);
            const std::span content = std::as_bytes(std::span(bytes, image->buffer_view->size));
            if (IsDDS(content))
                return ParseDDS(content);

            return DecodeImage(content).transform([colorSpace](ImageData&& picture)
                                                  { return CreateTextureData(std::move(picture), colorSpace); });
        }

        // Adds the node and everything below it, so parents come before their children.
        void AddNode(const cgltf_data& file, const cgltf_node& node, std::optional<std::size_t> parent, ModelData& model)
        {
            ModelNode& added = model.nodes.emplace_back();
            added.name = node.name != nullptr ? node.name : "";
            added.parent = parent;
            cgltf_node_transform_local(&node, glm::value_ptr(added.transform));
            if (node.mesh != nullptr)
                added.mesh = cgltf_mesh_index(&file, node.mesh);

            const std::size_t index = model.nodes.size() - 1;
            for (const cgltf_node* child : std::span(node.children, node.children_count))
                AddNode(file, *child, index, model);
        }
    }

    std::expected<ModelData, std::string> ParseModel(std::span<const std::byte> file)
    {
        const cgltf_options options{};
        cgltf_data* parsed = nullptr;
        if (cgltf_parse(&options, file.data(), file.size(), &parsed) != cgltf_result_success)
            return std::unexpected("This is not a glTF model");

        const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> gltf(parsed, &cgltf_free);

        // Without a path only the data inside the file is found; the check makes sure that nothing points outside of it.
        if (cgltf_load_buffers(&options, gltf.get(), nullptr) != cgltf_result_success ||
            cgltf_validate(gltf.get()) != cgltf_result_success)
            return std::unexpected("The model is damaged");

        if (gltf->scene == nullptr || gltf->materials_count != 1)
            return std::unexpected("The model needs one scene and one material");

        ModelData model;
        for (const cgltf_mesh& mesh : std::span(gltf->meshes, gltf->meshes_count))
        {
            std::expected<MeshData, std::string> data = ReadMesh(mesh);
            if (!data.has_value())
                return std::unexpected(data.error());

            model.meshes.push_back(std::move(*data));
        }

        for (const cgltf_node* node : std::span(gltf->scene->nodes, gltf->scene->nodes_count))
            AddNode(*gltf, *node, std::nullopt, model);

        const cgltf_material& material = gltf->materials[0];
        const cgltf_pbr_metallic_roughness& surface = material.pbr_metallic_roughness;
        for (const auto& [view, use, colorSpace, target] : {
                 std::tuple(&surface.base_color_texture, "color", ColorSpace::sRGB, &model.colorTexture),
                 std::tuple(&surface.metallic_roughness_texture, "surface", ColorSpace::Linear, &model.surfaceTexture),
                 std::tuple(&material.normal_texture, "normals", ColorSpace::Linear, &model.normalTexture),
             })
        {
            std::expected<TextureData, std::string> texture = ReadTexture(*view, use, colorSpace);
            if (!texture.has_value())
                return std::unexpected(texture.error());

            *target = std::move(*texture);
        }

        return model;
    }

    Bounds CalculateBounds(const ModelData& model)
    {
        Bounds bounds{.lowest = glm::vec3(std::numeric_limits<float>::max()),
                      .highest = glm::vec3(std::numeric_limits<float>::lowest())};
        std::vector<glm::mat4> transforms; // From the axes of every node to those of the model
        for (const ModelNode& node : model.nodes)
        {
            transforms.push_back(node.parent.has_value() ? transforms[*node.parent] * node.transform : node.transform);
            if (!node.mesh.has_value())
                continue;

            for (const Vertex& vertex : model.meshes[*node.mesh].vertices)
            {
                const glm::vec3 position(transforms.back() * glm::vec4(vertex.position, 1.0f));
                bounds.lowest = glm::min(bounds.lowest, position);
                bounds.highest = glm::max(bounds.highest, position);
            }
        }

        return bounds;
    }

    std::expected<ModelData, std::string> LoadModel(const std::filesystem::path& path)
    {
        const std::expected<std::vector<std::byte>, std::string> file = Core::ReadBinaryFile(path);
        if (!file.has_value())
            return std::unexpected(file.error());

        std::expected<ModelData, std::string> model = ParseModel(*file);
        if (!model.has_value())
            return std::unexpected(std::format("{}: {}", Core::ConvertToUTF8(path), model.error()));

        return model;
    }
}
