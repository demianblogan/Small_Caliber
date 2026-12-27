#include "Core/Files/TextFile.h"

#include "Core/Files/BinaryFile.h"

#include <cstddef>
#include <span>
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
        return WriteBinaryFile(path, std::as_bytes(std::span(text)));
    }
}
