#pragma once

#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Renderer
{
    // Reads one stage of a shader: "Mesh" and "Vertex" stand for the function VertexMain() of Shaders/Mesh.hlsl.
    // CMake/Shaders.cmake compiles the shaders and puts them next to the game.
    [[nodiscard]] std::expected<std::vector<std::byte>, std::string> LoadCompiledShader(std::string_view shaderName,
                                                                                        std::string_view stage);
}
