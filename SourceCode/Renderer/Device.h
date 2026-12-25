#pragma once

#include <directx/d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <expected>
#include <string>

namespace SmallCaliber::Renderer
{
    // The connection to the video card: everything on it is created through the device.
    class Device
    {
    public:
        // Takes the most powerful video card that can run the game. Returns a message for the player if there is none.
        [[nodiscard]] static std::expected<Device, std::string> Create();

        [[nodiscard]] ID3D12Device4* GetDevice() const noexcept;
        [[nodiscard]] IDXGIFactory6* GetFactory() const noexcept;

    private:
        Device(Microsoft::WRL::ComPtr<IDXGIFactory6> factory, Microsoft::WRL::ComPtr<ID3D12Device4> device) noexcept;

        // DXGI is the part of DirectX that knows the video cards and the monitors.
        Microsoft::WRL::ComPtr<IDXGIFactory6> m_factory;
        Microsoft::WRL::ComPtr<ID3D12Device4> m_device;
    };
}
