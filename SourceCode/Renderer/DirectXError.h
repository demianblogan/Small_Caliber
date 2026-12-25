#pragma once

#include <Windows.h>

#include <expected>
#include <string>
#include <string_view>

namespace SmallCaliber::Renderer
{
    // Functions of DirectX return an HRESULT, a number that is negative for a failure.

    // "CreateCommandQueue failed with 0x80070057"
    [[nodiscard]] std::string DescribeFailure(std::string_view call, HRESULT result);

    // Turns the HRESULT of a call into nothing or the description of its failure.
    [[nodiscard]] std::expected<void, std::string> CheckResult(std::string_view call, HRESULT result);

    // Says in words why the video card was lost. Takes what ID3D12Device::GetDeviceRemovedReason() returns.
    [[nodiscard]] std::string_view DescribeDeviceRemoval(HRESULT reason) noexcept;
}
