#include "Renderer/DirectXError.h"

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
}
