// Compares the pictures that two builds of the game have taken with --measure, pixel by pixel.
//
//   PictureComparer.exe <folder before> <folder after> [folder for the differences]
//
// Pictures with the same name are compared. In the pictures of the differences black means that nothing has changed.
// Returns 0 if all pictures could be compared, however different they are: whether a change is good, only an eye can say.

#include "Core/Files/BinaryFile.h"
#include "Core/Files/Path.h"
#include "Renderer/ImageComparison.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <expected>
#include <filesystem>
#include <print>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    using namespace SmallCaliber;

    std::expected<Renderer::ImageData, std::string> LoadImage(const std::filesystem::path& path)
    {
        const std::expected<std::vector<std::byte>, std::string> file = Core::ReadBinaryFile(path);
        if (!file.has_value())
            return std::unexpected(file.error());

        return Renderer::DecodeImage(*file);
    }

    // The path of the difference may be empty: then it is not saved.
    std::expected<void, std::string> ComparePictures(const std::filesystem::path& before, const std::filesystem::path& after,
                                                     const std::filesystem::path& differencePath)
    {
        const std::expected<Renderer::ImageData, std::string> first = LoadImage(before);
        if (!first.has_value())
            return std::unexpected(first.error());

        const std::expected<Renderer::ImageData, std::string> second = LoadImage(after);
        if (!second.has_value())
            return std::unexpected(second.error());

        const std::expected<Renderer::ImageDifference, std::string> difference = Renderer::CompareImages(*first, *second);
        if (!difference.has_value())
            return std::unexpected(difference.error());

        const double pixelCount = std::max(static_cast<double>(first->width) * first->height, 1.0);
        std::println("{:<40} {:>7} {:>9.4f} {:>9.3f}% {:>9.3f}%", Core::ConvertToUTF8(before.filename()), difference->largest,
                     difference->average, static_cast<double>(difference->changedPixelCount) / pixelCount * 100.0,
                     static_cast<double>(difference->visiblePixelCount) / pixelCount * 100.0);
        if (differencePath.empty())
            return {};

        const std::expected<std::vector<std::byte>, std::string> file = Renderer::EncodeImage(difference->picture);
        if (!file.has_value())
            return std::unexpected(file.error());

        return Core::WriteBinaryFile(differencePath, *file);
    }
}

// wmain() and not main(): only wide characters can hold every path of Windows.
int wmain(int argumentCount, wchar_t* arguments[])
{
    if (argumentCount != 3 && argumentCount != 4)
    {
        std::println(stderr, "PictureComparer.exe <folder before> <folder after> [folder for the differences]");
        return 1;
    }

    const std::filesystem::path before = arguments[1];
    const std::filesystem::path after = arguments[2];
    const std::filesystem::path differences = argumentCount == 4 ? arguments[3] : std::filesystem::path();

    std::vector<std::filesystem::path> names;
    std::error_code error;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(before, error))
        if (entry.path().extension() == ".png")
            names.push_back(entry.path().filename());
    std::ranges::sort(names);
    if (names.empty())
    {
        std::println(stderr, "There are no pictures in {}", Core::ConvertToUTF8(before));
        return 1;
    }

    std::println("{:<40} {:>7} {:>9} {:>10} {:>10}", "Picture", "Largest", "Average", "Changed", "Visible");
    bool areCompared = true;
    for (const std::filesystem::path& name : names)
    {
        const std::expected<void, std::string> compared =
            ComparePictures(before / name, after / name, differences.empty() ? differences : differences / name);
        if (!compared.has_value())
        {
            std::println(stderr, "{}: {}", Core::ConvertToUTF8(name), compared.error());
            areCompared = false;
        }
    }

    return areCompared ? 0 : 1;
}
