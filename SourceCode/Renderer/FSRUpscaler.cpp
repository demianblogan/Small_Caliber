#include "Renderer/FSRUpscaler.h"

#include "Core/BuildConfiguration.h"
#include "Core/Logging/Log.h"
#include "Platform/ExecutableDirectory.h"

#include <Windows.h>
#include <api/include/dx12/ffx_api_dx12.h>
#include <upscalers/include/ffx_upscale.h>
#include <wrl/client.h>

#include <cstdint>
#include <filesystem>
#include <format>
#include <string_view>
#include <utility>

namespace SmallCaliber::Renderer
{
    using namespace Core;

    namespace
    {
        // The functions of the library. It is loaded only when FSR is chosen: it is large, and the game runs without it.
        struct Functions
        {
            PfnFfxCreateContext createContext = nullptr;
            PfnFfxDestroyContext destroyContext = nullptr;
            PfnFfxQuery query = nullptr;
            PfnFfxDispatch dispatch = nullptr;
        };

        template <typename Function>
        void FindFunction(HMODULE library, const char* name, Function& function)
        {
            // Through void*, because the compiler warns about a cast between two kinds of functions.
            function = reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(library, name)));
        }

        std::expected<void, std::string> CheckReturnCode(std::string_view call, ffxReturnCode_t code)
        {
            if (code == FFX_API_RETURN_OK)
                return {};

            return std::unexpected(std::format("{} failed with the code {}", call, code));
        }

        void WriteMessage(std::uint32_t type, const wchar_t* message)
        {
            // The messages are English, so every letter can be made narrow by itself.
            std::string text;
            for (const wchar_t letter : std::wstring_view(message))
                text.push_back(letter < 128 ? static_cast<char>(letter) : '?');

            const LogLevel level = type == FFX_API_MESSAGE_TYPE_ERROR ? LogLevel::Error : LogLevel::Warning;
            Log::Write(LogCategory::Renderer, level, "FSR: {}", text);
        }

        // The library asks Direct3D for its features with an older function, and the debug layer warns about each of these
        // calls. We cannot change them, so this one message is silent as long as the object lives.
        class DeprecationSilence
        {
        public:
            explicit DeprecationSilence(ID3D12Device* device)
            {
                // Fails when the debug layer is not on. Then there are no messages either.
                if (FAILED(device->QueryInterface(IID_PPV_ARGS(&m_infoQueue))))
                    return;

                D3D12_MESSAGE_ID deprecation = D3D12_MESSAGE_ID_DEPRECATED_API;
                D3D12_INFO_QUEUE_FILTER filter{};
                filter.DenyList.NumIDs = 1;
                filter.DenyList.pIDList = &deprecation;
                if (FAILED(m_infoQueue->PushStorageFilter(&filter)))
                    m_infoQueue.Reset();
            }

            DeprecationSilence(const DeprecationSilence&) = delete;
            DeprecationSilence& operator=(const DeprecationSilence&) = delete;

            ~DeprecationSilence()
            {
                if (m_infoQueue != nullptr)
                    m_infoQueue->PopStorageFilter();
            }

        private:
            Microsoft::WRL::ComPtr<ID3D12InfoQueue> m_infoQueue;
        };

        FfxApiDimensions2D ConvertSize(Platform::WindowSize size)
        {
            return FfxApiDimensions2D{.width = static_cast<std::uint32_t>(size.width),
                                      .height = static_cast<std::uint32_t>(size.height)};
        }
    }

    struct FSRUpscaler::State
    {
        HMODULE library = nullptr;
        Functions functions;
        ffxContext context = nullptr;

        State() = default;

        State(const State&) = delete;
        State& operator=(const State&) = delete;

        ~State()
        {
            if (context != nullptr)
                functions.destroyContext(&context, nullptr);
            if (library != nullptr)
                FreeLibrary(library);
        }
    };

    std::expected<FSRUpscaler, std::string> FSRUpscaler::Create(ID3D12Device* device, Platform::WindowSize sceneSize,
                                                                Platform::WindowSize pictureSize)
    {
        const DeprecationSilence silence(device);
        auto state = std::make_unique<State>();

        const std::filesystem::path path = Platform::GetExecutableDirectory() / "FSR" / "amd_fidelityfx_loader_dx12.dll";
        state->library = LoadLibraryW(path.c_str());
        if (state->library == nullptr)
            return std::unexpected(std::format("The library of FSR cannot be loaded, error {}", GetLastError()));

        Functions& functions = state->functions;
        FindFunction(state->library, "ffxCreateContext", functions.createContext);
        FindFunction(state->library, "ffxDestroyContext", functions.destroyContext);
        FindFunction(state->library, "ffxQuery", functions.query);
        FindFunction(state->library, "ffxDispatch", functions.dispatch);
        if (functions.createContext == nullptr || functions.destroyContext == nullptr || functions.query == nullptr ||
            functions.dispatch == nullptr)
            return std::unexpected("The library of FSR lacks a function");

        ffxCreateBackendDX12Desc backendDescription{};
        backendDescription.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12;
        backendDescription.device = device;

        ffxCreateContextDescUpscale description{};
        description.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE;
        description.header.pNext = &backendDescription.header;
        description.flags =
            FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE | FFX_UPSCALE_ENABLE_DEPTH_INVERTED | FFX_UPSCALE_ENABLE_AUTO_EXPOSURE;
        if constexpr (IsDebugBuild)
            description.flags |= FFX_UPSCALE_ENABLE_DEBUG_CHECKING;
        description.maxRenderSize = ConvertSize(sceneSize);
        description.maxUpscaleSize = ConvertSize(pictureSize);
        description.fpMessage = WriteMessage;
        if (const auto created =
                CheckReturnCode("ffxCreateContext", functions.createContext(&state->context, &description.header, nullptr));
            !created.has_value())
            return std::unexpected(created.error());

        ffxQueryGetProviderVersion version{};
        version.header.type = FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION;
        const bool isVersionKnown =
            functions.query(&state->context, &version.header) == FFX_API_RETURN_OK && version.versionName != nullptr;
        Log::Write(LogCategory::Renderer, LogLevel::Info, "FSR {}: from {} x {} to {} x {}",
                   isVersionKnown ? version.versionName : "of an unknown version", sceneSize.width, sceneSize.height,
                   pictureSize.width, pictureSize.height);

        return FSRUpscaler(std::move(state));
    }

    FSRUpscaler::FSRUpscaler(std::unique_ptr<State> state) noexcept
        : m_state(std::move(state))
    {}

    FSRUpscaler::FSRUpscaler(FSRUpscaler&& other) noexcept = default;
    FSRUpscaler& FSRUpscaler::operator=(FSRUpscaler&& other) noexcept = default;

    FSRUpscaler::~FSRUpscaler() = default;

    std::expected<void, std::string> FSRUpscaler::Record(ID3D12GraphicsCommandList* commandList, const UpscalerFrame& frame)
    {
        ffxDispatchDescUpscale description{};
        description.header.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE;
        description.commandList = commandList;
        description.color = ffxApiGetResourceDX12(frame.color, FFX_API_RESOURCE_STATE_COMPUTE_READ);
        description.depth = ffxApiGetResourceDX12(frame.depth, FFX_API_RESOURCE_STATE_COMPUTE_READ);
        description.motionVectors = ffxApiGetResourceDX12(frame.motion, FFX_API_RESOURCE_STATE_COMPUTE_READ);
        description.output = ffxApiGetResourceDX12(frame.output, FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
        description.jitterOffset = FfxApiFloatCoords2D{.x = frame.jitter.x, .y = frame.jitter.y};

        // Our motion is counted in parts of the picture, FSR wants pixels.
        description.motionVectorScale = FfxApiFloatCoords2D{.x = static_cast<float>(frame.sceneSize.width),
                                                            .y = static_cast<float>(frame.sceneSize.height)};
        description.renderSize = ConvertSize(frame.sceneSize);

        // The game has a sharpening of its own, see ToneMapping.hlsl.
        description.enableSharpening = false;
        description.frameTimeDelta = frame.millisecondsSinceLastFrame;
        description.preExposure = 1.0f;
        description.reset = frame.isFirst;
        description.cameraNear = frame.nearDistance;
        description.cameraFar = frame.farDistance;
        description.cameraFovAngleVertical = frame.verticalFieldOfView;
        description.viewSpaceToMetersFactor = 1.0f;

        return CheckReturnCode("ffxDispatch", m_state->functions.dispatch(&m_state->context, &description.header));
    }
}
