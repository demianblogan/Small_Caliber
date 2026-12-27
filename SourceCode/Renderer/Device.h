#pragma once

#include <D3D12MemAlloc.h>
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

        // The name and the version of the driver, for people.
        [[nodiscard]] const std::string& GetDescription() const noexcept;

        [[nodiscard]] ID3D12Device4* GetDevice() const noexcept;
        [[nodiscard]] IDXGIFactory6* GetFactory() const noexcept;

        // Gives out the memory of the video card. It takes large blocks from Direct3D and divides them between resources:
        // asking Direct3D for each resource is slow.
        [[nodiscard]] D3D12MA::Allocator* GetAllocator() const noexcept;

    private:
        Device(Microsoft::WRL::ComPtr<IDXGIFactory6> factory, Microsoft::WRL::ComPtr<ID3D12Device4> device,
               Microsoft::WRL::ComPtr<D3D12MA::Allocator> allocator, std::string description) noexcept;

        // DXGI is the part of DirectX that knows the video cards and the monitors.
        Microsoft::WRL::ComPtr<IDXGIFactory6> m_factory;
        Microsoft::WRL::ComPtr<ID3D12Device4> m_device;
        Microsoft::WRL::ComPtr<D3D12MA::Allocator> m_allocator;
        std::string m_description;
    };
}
