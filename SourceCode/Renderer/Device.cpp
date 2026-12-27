#include "Renderer/Device.h"

#include "Core/BuildConfiguration.h"
#include "Core/Logging/Log.h"
#include "Renderer/DeviceFeatures.h"
#include "Renderer/DirectXError.h"

#include <Windows.h>

#include <cstddef>
#include <format>
#include <string_view>
#include <utility>
#include <vector>

namespace SmallCaliber::Renderer
{
    using namespace Core;
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // DirectX gives text in UTF-16, the log is in UTF-8.
        std::string ConvertToUTF8(std::wstring_view text)
        {
            const int length = static_cast<int>(text.size());
            // The first call only counts the bytes.
            const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);

            std::string result(static_cast<std::size_t>(size), '\0');
            WideCharToMultiByte(CP_UTF8, 0, text.data(), length, result.data(), size, nullptr, nullptr);

            return result;
        }

        // The debug layer checks every call of Direct3D 12 and explains mistakes, but makes the calls slower. It has to be
        // turned on before the device is created.
        void EnableDebugLayer()
        {
            ComPtr<ID3D12Debug> debug;
            const HRESULT result = D3D12GetDebugInterface(IID_PPV_ARGS(&debug));
            if (FAILED(result))
            {
                Log::Write(LogCategory::Renderer, LogLevel::Warning, "No debug layer: {}",
                           DescribeFailure("D3D12GetDebugInterface", result));
                return;
            }

            debug->EnableDebugLayer();
            Log::Write(LogCategory::Renderer, LogLevel::Info, "The debug layer is on");
        }

        // Called by the debug layer for every message, from the thread that made the mistake.
        void CALLBACK WriteDebugMessage(D3D12_MESSAGE_CATEGORY, D3D12_MESSAGE_SEVERITY severity, D3D12_MESSAGE_ID id,
                                        LPCSTR description, void*)
        {
            LogLevel level = LogLevel::Trace;
            if (severity == D3D12_MESSAGE_SEVERITY_CORRUPTION || severity == D3D12_MESSAGE_SEVERITY_ERROR)
                level = LogLevel::Error;
            else if (severity == D3D12_MESSAGE_SEVERITY_WARNING)
                level = LogLevel::Warning;

            Log::Write(LogCategory::Renderer, level, "Direct3D #{}: {}", std::to_underlying(id), description);
        }

        // Sends the messages of the debug layer to the log. The device keeps the connection until it is destroyed.
        // In the Output window of Visual Studio every message is seen twice, from the log and from Direct3D itself:
        // SetMuteDebugOutput() would silence the log as well.
        void ConnectDebugMessages(ID3D12Device* device)
        {
            ComPtr<ID3D12InfoQueue1> infoQueue;
            // Fails when the debug layer is not on, which has been logged already.
            if (FAILED(device->QueryInterface(IID_PPV_ARGS(&infoQueue))))
                return;

            DWORD cookie = 0; // Needed only to disconnect earlier
            const HRESULT result =
                infoQueue->RegisterMessageCallback(WriteDebugMessage, D3D12_MESSAGE_CALLBACK_FLAG_NONE, nullptr, &cookie);
            if (FAILED(result))
            {
                Log::Write(LogCategory::Renderer, LogLevel::Warning, "{}", DescribeFailure("RegisterMessageCallback", result));
                return;
            }

            // Under a debugger the program stops right at the wrong call.
            if (IsDebuggerPresent())
            {
                infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
                infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
            }
        }

        std::string DescribeAdapter(IDXGIAdapter1* adapter, std::string_view name)
        {
            // The version of the driver is four numbers of 16 bits, packed into one.
            LARGE_INTEGER driver{};
            adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &driver);

            return std::format("{}, driver {}.{}.{}.{}", name, HIWORD(driver.HighPart), LOWORD(driver.HighPart),
                               HIWORD(driver.LowPart), LOWORD(driver.LowPart));
        }

        // For the log: it shows at once what kind of computer an error comes from.
        void ReportAdapter(std::string_view name, const DXGI_ADAPTER_DESC1& description, const DeviceFeatures& features)
        {
            constexpr std::size_t Megabyte = 1024 * 1024;
            Log::Write(LogCategory::Renderer, LogLevel::Info, "Video card: {}", name);
            Log::Write(LogCategory::Renderer, LogLevel::Info, "Video memory: {} MB own, {} MB shared with the system",
                       description.DedicatedVideoMemory / Megabyte, description.SharedSystemMemory / Megabyte);
            Log::Write(LogCategory::Renderer, LogLevel::Info, "Direct3D 12 (Agility SDK {}): {}", D3D12_SDK_VERSION,
                       DescribeFeatures(features));
        }
    }

    std::expected<Device, std::string> Device::Create()
    {
        if constexpr (IsDebugBuild)
            EnableDebugLayer();

        ComPtr<IDXGIFactory6> factory;
        HRESULT result = CreateDXGIFactory2(0, IID_PPV_ARGS(&factory));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateDXGIFactory2", result));

        // Laptops often have two video cards. They come from the most powerful to the weakest; the first that fits is used.
        std::string problems;
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT index = 0; SUCCEEDED(
                 factory->EnumAdapterByGpuPreference(index, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)));
             ++index)
        {
            DXGI_ADAPTER_DESC1 description{};
            adapter->GetDesc1(&description);

            // A program of Windows that draws without a video card, far too slow for a game.
            if ((description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0)
                continue;

            const std::string name = ConvertToUTF8(description.Description);

            ComPtr<ID3D12Device4> device;
            result = D3D12CreateDevice(adapter.Get(), RequiredFeatures.featureLevel, IID_PPV_ARGS(&device));
            if (FAILED(result))
            {
                problems += std::format("\n{}: {}", name, DescribeFailure("D3D12CreateDevice", result));
                continue;
            }

            const DeviceFeatures features = ReadDeviceFeatures(device.Get());
            const std::vector<std::string> missingFeatures = ListMissingFeatures(features);
            if (!missingFeatures.empty())
            {
                for (const std::string& feature : missingFeatures)
                    problems += std::format("\n{}: no {}", name, feature);
                continue;
            }

            std::string adapterDescription = DescribeAdapter(adapter.Get(), name);
            ReportAdapter(adapterDescription, description, features);
            if constexpr (IsDebugBuild)
                ConnectDebugMessages(device.Get());

            const D3D12MA::ALLOCATOR_DESC allocatorDescription{
                .Flags = D3D12MA_RECOMMENDED_ALLOCATOR_FLAGS,
                .pDevice = device.Get(),
                .pAdapter = adapter.Get(),
            };
            ComPtr<D3D12MA::Allocator> allocator;
            result = D3D12MA::CreateAllocator(&allocatorDescription, &allocator);
            if (FAILED(result))
                return std::unexpected(DescribeFailure("D3D12MA::CreateAllocator", result));

            return Device(std::move(factory), std::move(device), std::move(allocator), std::move(adapterDescription));
        }

        return std::unexpected(std::format("No video card in this computer can run the game. It needs {}. "
                                           "Installing the newest driver may help.\n{}",
                                           DescribeFeatures(RequiredFeatures),
                                           problems.empty() ? "\nNo video card was found." : problems));
    }

    Device::Device(ComPtr<IDXGIFactory6> factory, ComPtr<ID3D12Device4> device, ComPtr<D3D12MA::Allocator> allocator,
                   std::string description) noexcept
        : m_factory(std::move(factory))
        , m_device(std::move(device))
        , m_allocator(std::move(allocator))
        , m_description(std::move(description))
    {}

    const std::string& Device::GetDescription() const noexcept
    {
        return m_description;
    }

    ID3D12Device4* Device::GetDevice() const noexcept
    {
        return m_device.Get();
    }

    IDXGIFactory6* Device::GetFactory() const noexcept
    {
        return m_factory.Get();
    }

    D3D12MA::Allocator* Device::GetAllocator() const noexcept
    {
        return m_allocator.Get();
    }
}
