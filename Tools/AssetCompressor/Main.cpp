// Makes the model that players receive from the one in Assets/Models: the same file, but its three PNG pictures become
// textures that the video card can read as they are, with all mip levels. The build runs it for every model that has changed.
//
//   AssetCompressor.exe <Assets/Models/Name.glb> <output.glb>
//   AssetCompressor.exe <Assets/Textures/Name.png> <output.dds>
//
// Only the game reads such a model: other programs do not expect these textures inside of a .glb file.
//
// The name of a single texture says what it holds: "...Color" are colors, "...Normals" two numbers for a direction, and all
// others are plain numbers.

#include "Core/Files/BinaryFile.h"
#include "Renderer/ImageData.h"

#include <DirectXTex.h>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <print>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber
{
    namespace
    {
        using Bytes = std::vector<std::byte>;

        // A .glb file is a header and two chunks: a description in JSON and the numbers that it describes.
        struct Model
        {
            nlohmann::json description;
            std::span<const std::byte> numbers;
        };

        constexpr std::uint32_t FileMagic = 0x46546C67;        // "glTF"
        constexpr std::uint32_t DescriptionMagic = 0x4E4F534A; // "JSON"
        constexpr std::uint32_t NumbersMagic = 0x004E4942;     // "BIN"
        constexpr std::uint32_t FileVersion = 2;
        constexpr std::size_t FileHeaderSize = 12;
        constexpr std::size_t ChunkHeaderSize = 8;
        constexpr std::size_t Alignment = 4;

        std::uint32_t ReadNumber(std::span<const std::byte> bytes, std::size_t offset)
        {
            if (offset + sizeof(std::uint32_t) > bytes.size())
                throw std::runtime_error("The file ends too early");

            std::uint32_t number = 0;
            std::memcpy(&number, bytes.data() + offset, sizeof(number));

            return number;
        }

        void AddNumber(Bytes& bytes, std::size_t number)
        {
            const auto value = static_cast<std::uint32_t>(number);
            bytes.append_range(std::as_bytes(std::span(&value, 1)));
        }

        void AddPadding(Bytes& bytes, std::byte padding)
        {
            while (bytes.size() % Alignment != 0)
                bytes.push_back(padding);
        }

        std::span<const std::byte> ReadChunk(std::span<const std::byte> file, std::size_t offset, std::uint32_t magic)
        {
            const std::size_t size = ReadNumber(file, offset);
            if (ReadNumber(file, offset + 4) != magic || offset + ChunkHeaderSize + size > file.size())
                throw std::runtime_error("The chunks of the file are damaged");

            return file.subspan(offset + ChunkHeaderSize, size);
        }

        Model ReadModel(std::span<const std::byte> file)
        {
            if (ReadNumber(file, 0) != FileMagic || ReadNumber(file, 4) != FileVersion)
                throw std::runtime_error("This is not a .glb file");

            const std::span description = ReadChunk(file, FileHeaderSize, DescriptionMagic);
            const std::string_view text(reinterpret_cast<const char*>(description.data()), description.size());

            return Model{
                .description = nlohmann::json::parse(text),
                .numbers = ReadChunk(file, FileHeaderSize + ChunkHeaderSize + description.size(), NumbersMagic),
            };
        }

        void Check(HRESULT result, std::string_view action)
        {
            if (FAILED(result))
                throw std::runtime_error(std::format("{} failed: 0x{:08X}", action, static_cast<std::uint32_t>(result)));
        }

        // The content of a DDS file with the compressed picture.
        Bytes CompressPicture(std::span<const std::byte> png, DXGI_FORMAT format)
        {
            std::expected<Renderer::ImageData, std::string> picture = Renderer::DecodeImage(png);
            if (!picture.has_value())
                throw std::runtime_error(picture.error());

            if (picture->width % 4 != 0 || picture->height % 4 != 0)
                throw std::runtime_error("The sides of a picture must be multiples of 4");

            const bool isColor = format == DXGI_FORMAT_BC7_UNORM_SRGB;
            std::vector<Renderer::ImageData> levels = Renderer::CreateMipLevels(
                std::move(*picture), isColor ? Renderer::ColorSpace::sRGB : Renderer::ColorSpace::Linear);

            std::vector<DirectX::Image> images;
            for (Renderer::ImageData& level : levels)
            {
                const auto width = static_cast<std::size_t>(level.width);
                const auto height = static_cast<std::size_t>(level.height);
                images.push_back(DirectX::Image{
                    .width = width,
                    .height = height,
                    .format = DXGI_FORMAT_R8G8B8A8_UNORM,
                    .rowPitch = width * 4,
                    .slicePitch = width * height * 4,
                    .pixels = reinterpret_cast<std::uint8_t*>(level.pixels.data()),
                });
            }

            // The library would convert between sRGB and linear numbers, so it hears about sRGB only after the compression.
            const DXGI_FORMAT plainFormat = isColor ? DXGI_FORMAT_BC7_UNORM : format;
            DirectX::TexMetadata description{
                .width = images.front().width,
                .height = images.front().height,
                .depth = 1,
                .arraySize = 1,
                .mipLevels = images.size(),
                .miscFlags = 0,
                .miscFlags2 = 0,
                .format = DXGI_FORMAT_R8G8B8A8_UNORM,
                .dimension = DirectX::TEX_DIMENSION_TEXTURE2D,
            };
            // The quick way: half a minute for a tank instead of many, and the difference cannot be seen.
            constexpr DirectX::TEX_COMPRESS_FLAGS Flags = DirectX::TEX_COMPRESS_PARALLEL | DirectX::TEX_COMPRESS_BC7_QUICK;
            DirectX::ScratchImage compressed;
            Check(DirectX::Compress(images.data(), images.size(), description, plainFormat, Flags,
                                    DirectX::TEX_THRESHOLD_DEFAULT, compressed),
                  "Compress");
            if (!compressed.OverrideFormat(format))
                throw std::runtime_error("The format could not be set");

            DirectX::Blob file;
            Check(DirectX::SaveToDDSMemory(compressed.GetImages(), compressed.GetImageCount(), compressed.GetMetadata(),
                                           DirectX::DDS_FLAGS_FORCE_DX10_EXT, file),
                  "SaveToDDSMemory");
            const auto* first = reinterpret_cast<const std::byte*>(file.GetConstBufferPointer());

            return Bytes(first, first + file.GetBufferSize());
        }

        // The compressed pictures by the number of the buffer view in which they lie.
        std::map<std::size_t, Bytes> CompressPictures(Model& model)
        {
            nlohmann::json& description = model.description;
            const nlohmann::json& material = description.at("materials").at(0);
            const nlohmann::json& surface = material.at("pbrMetallicRoughness");

            std::map<std::size_t, Bytes> pictures;
            for (const auto& [texture, format] : {
                     std::pair(&surface.at("baseColorTexture"), DXGI_FORMAT_BC7_UNORM_SRGB),
                     std::pair(&surface.at("metallicRoughnessTexture"), DXGI_FORMAT_BC7_UNORM),
                     // Two exact numbers are better for a direction than three rough ones; the shader finds the third.
                     std::pair(&material.at("normalTexture"), DXGI_FORMAT_BC5_UNORM),
                 })
            {
                const auto textureIndex = texture->at("index").get<std::size_t>();
                const auto imageIndex = description.at("textures").at(textureIndex).at("source").get<std::size_t>();
                nlohmann::json& image = description.at("images").at(imageIndex);
                const auto viewIndex = image.at("bufferView").get<std::size_t>();
                const nlohmann::json& view = description.at("bufferViews").at(viewIndex);
                const auto offset = view.value("byteOffset", std::size_t{0});
                const auto size = view.at("byteLength").get<std::size_t>();
                if (offset + size > model.numbers.size())
                    throw std::runtime_error("A picture lies outside of the file");

                pictures[viewIndex] = CompressPicture(model.numbers.subspan(offset, size), format);
                image["mimeType"] = "image/vnd-ms.dds";
            }

            return pictures;
        }

        // The same file with the new pictures in place of the old ones.
        Bytes WriteModel(Model& model, const std::map<std::size_t, Bytes>& pictures)
        {
            Bytes numbers;
            nlohmann::json& views = model.description.at("bufferViews");
            for (std::size_t index = 0; index < views.size(); ++index)
            {
                nlohmann::json& view = views[index];
                const auto picture = pictures.find(index);
                const std::span<const std::byte> content =
                    picture != pictures.end() ? std::span<const std::byte>(picture->second)
                                              : model.numbers.subspan(view.value("byteOffset", std::size_t{0}),
                                                                      view.at("byteLength").get<std::size_t>());
                view["byteOffset"] = numbers.size();
                view["byteLength"] = content.size();
                numbers.append_range(content);
                AddPadding(numbers, std::byte{0});
            }
            model.description.at("buffers").at(0)["byteLength"] = numbers.size();

            const std::string text = model.description.dump();
            Bytes description;
            description.append_range(std::as_bytes(std::span(text)));
            AddPadding(description, std::byte{' '});

            Bytes file;
            AddNumber(file, FileMagic);
            AddNumber(file, FileVersion);
            AddNumber(file, FileHeaderSize + ChunkHeaderSize + description.size() + ChunkHeaderSize + numbers.size());
            AddNumber(file, description.size());
            AddNumber(file, DescriptionMagic);
            file.append_range(description);
            AddNumber(file, numbers.size());
            AddNumber(file, NumbersMagic);
            file.append_range(numbers);

            return file;
        }

        void CompressModel(const std::filesystem::path& source, const std::filesystem::path& target)
        {
            const std::expected<Bytes, std::string> file = Core::ReadBinaryFile(source);
            if (!file.has_value())
                throw std::runtime_error(file.error());

            Model model = ReadModel(*file);
            const std::map<std::size_t, Bytes> pictures = CompressPictures(model);
            if (const auto written = Core::WriteBinaryFile(target, WriteModel(model, pictures)); !written.has_value())
                throw std::runtime_error(written.error());
        }

        void CompressTexture(const std::filesystem::path& source, const std::filesystem::path& target)
        {
            const std::expected<Bytes, std::string> file = Core::ReadBinaryFile(source);
            if (!file.has_value())
                throw std::runtime_error(file.error());

            const std::wstring name = source.stem().wstring();
            DXGI_FORMAT format = DXGI_FORMAT_BC7_UNORM;
            if (name.ends_with(L"Color"))
                format = DXGI_FORMAT_BC7_UNORM_SRGB;
            else if (name.ends_with(L"Normals"))
                format = DXGI_FORMAT_BC5_UNORM;

            if (const auto written = Core::WriteBinaryFile(target, CompressPicture(*file, format)); !written.has_value())
                throw std::runtime_error(written.error());
        }
    }
}

int wmain(int argumentCount, wchar_t** arguments)
{
    if (argumentCount != 3)
    {
        std::println(stderr, "AssetCompressor.exe <model.glb or texture.png> <output>");
        return 1;
    }

    try
    {
        const std::filesystem::path source = arguments[1];
        if (source.extension() == L".glb")
            SmallCaliber::CompressModel(source, arguments[2]);
        else
            SmallCaliber::CompressTexture(source, arguments[2]);

        return 0;
    }
    catch (const std::exception& exception)
    {
        // In this form Visual Studio lists the message as an error of the build.
        std::println(stderr, "AssetCompressor : error : {}: {}", std::filesystem::path(arguments[1]).string(),
                     exception.what());
        return 1;
    }
}
