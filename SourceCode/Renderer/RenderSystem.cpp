#include "Renderer/RenderSystem.h"

#include "Renderer/Device.h"

#include <utility>

namespace SmallCaliber::Renderer
{
    struct RenderSystem::State
    {
        Device device;
    };

    std::expected<RenderSystem, std::string> RenderSystem::Create()
    {
        std::expected<Device, std::string> device = Device::Create();
        if (!device.has_value())
            return std::unexpected(device.error());

        return RenderSystem(std::make_unique<State>(std::move(*device)));
    }

    RenderSystem::RenderSystem(std::unique_ptr<State> state) noexcept
        : m_state(std::move(state))
    {}

    RenderSystem::RenderSystem(RenderSystem&& other) noexcept = default;
    RenderSystem& RenderSystem::operator=(RenderSystem&& other) noexcept = default;

    RenderSystem::~RenderSystem() = default;
}
