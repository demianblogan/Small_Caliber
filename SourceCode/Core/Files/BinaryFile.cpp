#include "Core/Files/BinaryFile.h"

#include "Core/Files/Path.h"

#include <cstdint>
#include <format>
#include <fstream>
#include <system_error>

namespace SmallCaliber::Core
{
    std::expected<std::vector<std::byte>, std::string> ReadBinaryFile(const std::filesystem::path& path)
    {
        std::error_code error;
        const std::uintmax_t size = std::filesystem::file_size(path, error);
        if (error)
            return std::unexpected(std::format("The file {} was not found", ConvertToUTF8(path)));

        std::vector<std::byte> bytes(static_cast<std::size_t>(size));
        std::ifstream file(path, std::ios::binary);
        file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!file)
            return std::unexpected(std::format("The file {} could not be read", ConvertToUTF8(path)));

        return bytes;
    }

    std::expected<void, std::string> WriteBinaryFile(const std::filesystem::path& path, std::span<const std::byte> bytes)
    {
        std::error_code error;
        if (path.has_parent_path())
            std::filesystem::create_directories(path.parent_path(), error);

        // Written beside the old file first; renaming then replaces the old one in a single step.
        std::filesystem::path temporaryPath = path;
        temporaryPath += ".tmp";

        std::ofstream file(temporaryPath, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        file.close();
        if (!file)
            return std::unexpected(std::format("The file {} could not be written", ConvertToUTF8(temporaryPath)));

        std::filesystem::rename(temporaryPath, path, error);
        if (error)
            return std::unexpected(std::format("The file {} could not be replaced", ConvertToUTF8(path)));

        return {};
    }
}
