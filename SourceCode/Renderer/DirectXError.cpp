#include "Renderer/DirectXError.h"

#include <dxgi.h>

#include <cstdint>
#include <format>

namespace SmallCaliber::Renderer
{
    std::string DescribeFailure(std::string_view call, HRESULT result)
    {
        return std::format("{} failed with 0x{:08X}", call, static_cast<std::uint32_t>(result));
    }

    std::expected<void, std::string> CheckResult(std::string_view call, HRESULT result)
    {
        if (FAILED(result))
            return std::unexpected(DescribeFailure(call, result));

        return {};
    }

    std::string_view DescribeDeviceRemoval(HRESULT reason) noexcept
    {
        switch (reason)
        {
            case DXGI_ERROR_DEVICE_HUNG:
                return "it stopped answering because of wrong commands of the game";
            case DXGI_ERROR_DEVICE_REMOVED:
                return "it was disconnected, turned off, or its driver was updated";
            case DXGI_ERROR_DEVICE_RESET:
                return "it was restarted after wrong commands";
            case DXGI_ERROR_DRIVER_INTERNAL_ERROR:
                return "its driver has failed";
            case DXGI_ERROR_INVALID_CALL:
                return "the game used it in a wrong way";
            case E_OUTOFMEMORY:
                return "there was not enough memory";
            default:
                return "the reason is unknown";
        }
    }
}
