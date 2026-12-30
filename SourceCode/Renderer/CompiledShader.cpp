#include "Renderer/CompiledShader.h"

#include "Core/Files/BinaryFile.h"
#include "Platform/ExecutableDirectory.h"

#include <filesystem>
#include <format>

namespace SmallCaliber::Renderer
{
    std::expected<std::vector<std::byte>, std::string> LoadCompiledShader(std::string_view shaderName, std::string_view stage)
    {
        const std::filesystem::path fileName = std::format("{}.{}.cso", shaderName, stage);

        return Core::ReadBinaryFile(Platform::GetExecutableDirectory() / "Shaders" / fileName);
    }
}
