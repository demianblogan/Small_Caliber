#include "Core/Files/TextFile.h"

#include "Core/Files/BinaryFile.h"
#include "Core/Files/Path.h"

#include <cstddef>
#include <format>
#include <fstream>
#include <system_error>
#include <vector>

namespace SmallCaliber::Core
{
    std::expected<std::string, std::string> ReadTextFile(const std::filesystem::path& path)
    {
        const std::expected<std::vector<std::byte>, std::string> bytes = ReadBinaryFile(path);
        if (!bytes.has_value())
            return std::unexpected(bytes.error());

        return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
    }

    std::expected<void, std::string> WriteTextFile(const std::filesystem::path& path, std::string_view text)
    {
        std::error_code error;
        if (path.has_parent_path())
            std::filesystem::create_directories(path.parent_path(), error);

        // Written beside the old file first; renaming then replaces the old one in a single step.
        std::filesystem::path temporaryPath = path;
        temporaryPath += ".tmp";

        std::ofstream file(temporaryPath, std::ios::binary | std::ios::trunc);
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        file.close();
        if (!file)
            return std::unexpected(std::format("The file {} could not be written", ConvertToUTF8(temporaryPath)));

        std::filesystem::rename(temporaryPath, path, error);
        if (error)
            return std::unexpected(std::format("The file {} could not be replaced", ConvertToUTF8(path)));

        return {};
    }
}
