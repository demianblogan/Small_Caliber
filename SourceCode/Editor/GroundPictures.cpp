#include "Editor/GroundPictures.h"

#include "Core/Files/BinaryFile.h"
#include "Core/Logging/Log.h"
#include "Platform/ExecutableDirectory.h"
#include "Renderer/ImageData.h"

#include <cstddef>
#include <expected>
#include <string>
#include <utility>
#include <vector>

namespace SmallCaliber::Editor
{
    using namespace Core;

    GroundPictures GroundPictures::Load(Renderer::RenderSystem& renderSystem)
    {
        GroundPictures pictures;
        const std::expected<std::uint64_t, std::string> texture =
            ReadBinaryFile(Platform::GetExecutableDirectory() / "Assets" / "Editor" / "GroundPictures.png")
                .and_then([](const std::vector<std::byte>& file) { return Renderer::DecodeImage(file); })
                .and_then([&renderSystem](Renderer::ImageData image)
                          { return renderSystem.AddInterfacePicture(std::move(image), "Pictures of the ground"); });
        if (texture.has_value())
            pictures.m_texture = *texture;
        else
            Log::Write(LogCategory::Gameplay, LogLevel::Warning, "The editor has no pictures of the ground: {}",
                       texture.error());

        return pictures;
    }

    TilePicture GroundPictures::Find(GroundPicture picture) const noexcept
    {
        constexpr float Count = static_cast<float>(std::to_underlying(GroundPicture::Stubble) + 1);

        const auto number = static_cast<float>(std::to_underlying(picture));

        return TilePicture{.texture = m_texture, .start = {number / Count, 0.0f}, .end = {(number + 1.0f) / Count, 1.0f}};
    }
}
