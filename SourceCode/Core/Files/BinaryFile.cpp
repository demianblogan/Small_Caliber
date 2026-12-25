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
}
