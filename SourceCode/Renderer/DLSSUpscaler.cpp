#include "Renderer/DLSSUpscaler.h"

#include "Core/Files/Path.h"
#include "Core/Logging/Log.h"
#include "Platform/ExecutableDirectory.h"
#include "Platform/UserDirectory.h"

#include <Windows.h>
#include <nvsdk_ngx_helpers.h>
#include <wrl/client.h>

#include <array>
#include <cstddef>
#include <deque>
#include <filesystem>
#include <format>
#include <mutex>
#include <string_view>
#include <utility>

namespace SmallCaliber::Renderer
{
    using namespace Core;
    using Microsoft::WRL::ComPtr;

    namespace
    {
        constexpr UINT NVIDIAVendor = 0x10DE;

        // Tells the driver which game this is. Made once at random and must stay the same.
        constexpr const char* ProjectID = "f9677d5a-93a1-40a0-a06b-98b53da2c417";
        constexpr const char* EngineVersion = "1.0";

        // How DLSS calls a preset, and where it reads the model for it.
        struct PresetNames
        {
            NVSDK_NGX_PerfQuality_Value quality;
            const char* modelParameter;

            // F was made for the largest and the smallest scene, E for those between them. NVIDIA calls both deprecated: a
            // later version of DLSS may not have them anymore, and then takes a model of its own choice.
            NVSDK_NGX_DLSS_Hint_Render_Preset convolutionalModel;
        };

        // In the order of the presets.
        constexpr std::array<PresetNames, DLSSPresetNames.size()> NamesOfPresets{
            PresetNames{NVSDK_NGX_PerfQuality_Value_DLAA, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_DLAA,
                        NVSDK_NGX_DLSS_Hint_Render_Preset_F},
            PresetNames{NVSDK_NGX_PerfQuality_Value_MaxQuality, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Quality,
                        NVSDK_NGX_DLSS_Hint_Render_Preset_E},
            PresetNames{NVSDK_NGX_PerfQuality_Value_Balanced, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Balanced,
                        NVSDK_NGX_DLSS_Hint_Render_Preset_E},
            PresetNames{NVSDK_NGX_PerfQuality_Value_MaxPerf, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Performance,
                        NVSDK_NGX_DLSS_Hint_Render_Preset_E},
            PresetNames{NVSDK_NGX_PerfQuality_Value_UltraPerformance,
                        NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_UltraPerformance, NVSDK_NGX_DLSS_Hint_Render_Preset_F},
        };

        // NVIDIA recommends the newer M and L for the two smallest presets, but on a GeForce RTX 3060 they make them slower
        // than Quality with K.
        constexpr NVSDK_NGX_DLSS_Hint_Render_Preset TransformerModel = NVSDK_NGX_DLSS_Hint_Render_Preset_K;

        // The folder with the files of the player. Its name is often the name of a person.
        std::string FindHomeDirectory()
        {
            std::array<wchar_t, MAX_PATH> path{};
            const DWORD length = GetEnvironmentVariableW(L"USERPROFILE", path.data(), static_cast<DWORD>(path.size()));
            if (length == 0 || length >= path.size())
                return {};

            return ConvertToUTF8(std::filesystem::path(path.data()));
        }

        // NGX tells hundreds of things about its work and does not say how serious they are. So the last ones are only
        // remembered, and written to the log when something has failed: then only they explain it.
        class MessageHistory
        {
        public:
            void Add(std::string message)
            {
                const std::scoped_lock lock(m_mutex);
                m_messages.push_back(std::move(message));
                if (m_messages.size() > MaxMessageCount)
                    m_messages.pop_front();
            }

            void WriteToLog()
            {
                const std::scoped_lock lock(m_mutex);
                for (const std::string& message : m_messages)
                    Log::Write(LogCategory::Renderer, LogLevel::Info, "DLSS: {}", message);
                m_messages.clear();
            }

        private:
            static constexpr std::size_t MaxMessageCount = 100;

            std::mutex m_mutex;
            std::deque<std::string> m_messages;
        };

        // One for the whole program, because NGX calls a plain function.
        MessageHistory& GetMessageHistory()
        {
            static MessageHistory history;

            return history;
        }

        std::expected<void, std::string> CheckNGXResult(std::string_view call, NVSDK_NGX_Result result)
        {
            if (NVSDK_NGX_SUCCEED(result))
                return {};

            GetMessageHistory().WriteToLog();

            return std::unexpected(std::format("{} failed with the code {:#x}", call, static_cast<unsigned int>(result)));
        }

        // Called from any thread.
        void NVSDK_CONV WriteMessage(const char* message, NVSDK_NGX_Logging_Level, NVSDK_NGX_Feature)
        {
            // The messages contain paths, and players send their logs to others.
            static const std::string homeDirectory = FindHomeDirectory();

            std::string_view text(message);
            while (text.ends_with('\n') || text.ends_with('\r'))
                text.remove_suffix(1);

            GetMessageHistory().Add(ReplaceFolder(text, homeDirectory, "~"));
        }

        // What NGX, the part of the driver that runs DLSS, needs to know about the game.
        struct GameDescription
        {
            // NGX may write files there.
            std::filesystem::path dataDirectory = Platform::GetUserDirectory();

            std::filesystem::path libraryDirectory = Platform::GetExecutableDirectory() / "DLSS";
            const wchar_t* libraryPath = libraryDirectory.c_str();
            NVSDK_NGX_FeatureCommonInfo info{};

            GameDescription()
            {
                info.PathListInfo.Path = &libraryPath;
                info.PathListInfo.Length = 1;
                info.LoggingInfo.LoggingCallback = WriteMessage;
                info.LoggingInfo.MinimumLoggingLevel = NVSDK_NGX_LOGGING_LEVEL_ON;
                info.LoggingInfo.DisableOtherLoggingSinks = true;
            }

            // It holds addresses of its own parts.
            GameDescription(const GameDescription&) = delete;
            GameDescription& operator=(const GameDescription&) = delete;
        };

        std::string DescribeObstacles(unsigned int obstacles)
        {
            if ((obstacles & NVSDK_NGX_FeatureSupportResult_AdapterUnsupported) != 0)
                return "the video card is not a GeForce RTX";
            if ((obstacles & NVSDK_NGX_FeatureSupportResult_DriverVersionUnsupported) != 0)
                return "the driver of the video card is too old";
            if ((obstacles & NVSDK_NGX_FeatureSupportResult_OSVersionBelowMinimumSupported) != 0)
                return "this version of Windows is too old";

            return std::format("the driver gives the reason {}", obstacles);
        }

        std::expected<void, std::string> CheckAvailability(NVSDK_NGX_Parameter* parameters)
        {
            int isDriverOld = 0;
            if (NVSDK_NGX_SUCCEED(parameters->Get(NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver, &isDriverOld)) &&
                isDriverOld != 0)
            {
                unsigned int major = 0;
                unsigned int minor = 0;
                parameters->Get(NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMajor, &major);
                parameters->Get(NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMinor, &minor);
                return std::unexpected(std::format("The driver must be {}.{} or newer", major, minor));
            }

            int isAvailable = 0;
            const NVSDK_NGX_Result asked = parameters->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &isAvailable);
            if (NVSDK_NGX_SUCCEED(asked) && isAvailable != 0)
                return {};

            GetMessageHistory().WriteToLog();
            int reason = 0;
            parameters->Get(NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult, &reason);

            return std::unexpected(
                std::format("DLSS is not available, the driver gives the code {:#x}", static_cast<unsigned int>(reason)));
        }
    }

    struct DLSSUpscaler::State
    {
        ComPtr<ID3D12Device> device;
        NVSDK_NGX_Parameter* parameters = nullptr;
        NVSDK_NGX_Handle* feature = nullptr; // DLSS for one preset and one size, made by the first Record()

        // What the next feature is made for.
        DLSSPreset preset = DLSSPreset::DLAA;
        Platform::WindowSize sceneSize;
        Platform::WindowSize pictureSize;

        // Only for an NGX that has been started.
        explicit State(ID3D12Device* newDevice)
            : device(newDevice)
        {}

        State(const State&) = delete;
        State& operator=(const State&) = delete;

        ~State()
        {
            ReleaseFeature();
            if (parameters != nullptr)
                NVSDK_NGX_D3D12_DestroyParameters(parameters);
            NVSDK_NGX_D3D12_Shutdown1(device.Get());
        }

        void ReleaseFeature() noexcept
        {
            if (feature != nullptr)
                NVSDK_NGX_D3D12_ReleaseFeature(std::exchange(feature, nullptr));
        }

        std::expected<void, std::string> CreateFeature(ID3D12GraphicsCommandList* commandList)
        {
            NVSDK_NGX_DLSS_Create_Params description{};
            description.Feature.InWidth = static_cast<unsigned int>(sceneSize.width);
            description.Feature.InHeight = static_cast<unsigned int>(sceneSize.height);
            description.Feature.InTargetWidth = static_cast<unsigned int>(pictureSize.width);
            description.Feature.InTargetHeight = static_cast<unsigned int>(pictureSize.height);
            description.Feature.InPerfQualityValue = NamesOfPresets[static_cast<std::size_t>(preset)].quality;
            // "LowRes": the motion is as large as the scene and not as the picture.
            description.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_IsHDR | NVSDK_NGX_DLSS_Feature_Flags_MVLowRes |
                                               NVSDK_NGX_DLSS_Feature_Flags_DepthInverted |
                                               NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;

            // The computer has one video card for the game, its number is always the first bit.
            constexpr unsigned int NodeMask = 1;

            return CheckNGXResult("The start of DLSS", NGX_D3D12_CREATE_DLSS_EXT(commandList, NodeMask, NodeMask, &feature,
                                                                                 parameters, &description));
        }
    };

    std::expected<void, std::string> DLSSUpscaler::CheckVideoCard(IDXGIFactory6* factory, ID3D12Device* device)
    {
        ComPtr<IDXGIAdapter1> adapter;
        DXGI_ADAPTER_DESC1 description{};
        if (FAILED(factory->EnumAdapterByLuid(device->GetAdapterLuid(), IID_PPV_ARGS(&adapter))) ||
            FAILED(adapter->GetDesc1(&description)))
            return std::unexpected("the video card was not found again");
        if (description.VendorId != NVIDIAVendor)
            return std::unexpected("the video card is not a GeForce RTX");

        const GameDescription game;
        NVSDK_NGX_FeatureDiscoveryInfo question{};
        question.SDKVersion = NVSDK_NGX_Version_API;
        question.FeatureID = NVSDK_NGX_Feature_SuperSampling;
        question.Identifier.IdentifierType = NVSDK_NGX_Application_Identifier_Type_Project_Id;
        question.Identifier.v.ProjectDesc.ProjectId = ProjectID;
        question.Identifier.v.ProjectDesc.EngineType = NVSDK_NGX_ENGINE_TYPE_CUSTOM;
        question.Identifier.v.ProjectDesc.EngineVersion = EngineVersion;
        question.ApplicationDataPath = game.dataDirectory.c_str();
        question.FeatureInfo = &game.info;

        // An older driver may not know the question. That says nothing about DLSS.
        NVSDK_NGX_FeatureRequirement requirement{};
        const NVSDK_NGX_Result asked = NVSDK_NGX_D3D12_GetFeatureRequirements(adapter.Get(), &question, &requirement);
        const auto obstacles = static_cast<unsigned int>(requirement.FeatureSupported);
        if (NVSDK_NGX_FAILED(asked) || obstacles == NVSDK_NGX_FeatureSupportResult_Supported)
            return {};

        return std::unexpected(DescribeObstacles(obstacles));
    }

    std::expected<DLSSUpscaler, std::string> DLSSUpscaler::Create(ID3D12Device* device)
    {
        const GameDescription game;
        if (const auto started = CheckNGXResult(
                "The start of NGX",
                NVSDK_NGX_D3D12_Init_with_ProjectID(ProjectID, NVSDK_NGX_ENGINE_TYPE_CUSTOM, EngineVersion,
                                                    game.dataDirectory.c_str(), device, &game.info, NVSDK_NGX_Version_API));
            !started.has_value())
            return std::unexpected(started.error());

        auto state = std::make_unique<State>(device);
        if (const auto created = CheckNGXResult("NVSDK_NGX_D3D12_GetCapabilityParameters",
                                                NVSDK_NGX_D3D12_GetCapabilityParameters(&state->parameters));
            !created.has_value())
            return std::unexpected(created.error());

        if (const auto available = CheckAvailability(state->parameters); !available.has_value())
            return std::unexpected(available.error());

        // Otherwise NGX would keep the memory of a preset that is not used anymore.
        state->parameters->Set(NVSDK_NGX_Parameter_FreeMemOnReleaseFeature, 1);

        return DLSSUpscaler(std::move(state));
    }

    DLSSUpscaler::DLSSUpscaler(std::unique_ptr<State> state) noexcept
        : m_state(std::move(state))
    {}

    DLSSUpscaler::DLSSUpscaler(DLSSUpscaler&& other) noexcept = default;
    DLSSUpscaler& DLSSUpscaler::operator=(DLSSUpscaler&& other) noexcept = default;

    DLSSUpscaler::~DLSSUpscaler() = default;

    std::expected<Platform::WindowSize, std::string> DLSSUpscaler::SetPreset(DLSSPreset preset, DLSSModel model,
                                                                             Platform::WindowSize pictureSize)
    {
        m_state->ReleaseFeature();

        const PresetNames& names = NamesOfPresets[static_cast<std::size_t>(preset)];
        m_state->parameters->Set(
            names.modelParameter,
            static_cast<unsigned int>(model == DLSSModel::Transformer ? TransformerModel : names.convolutionalModel));

        // Only the best size is used. The range is for games that change the size all the time, and the sharpness is not
        // supported anymore.
        unsigned int width = 0;
        unsigned int height = 0;
        unsigned int unusedSize = 0;
        float unusedSharpness = 0.0f;
        if (const auto asked = CheckNGXResult(
                "The question for the size of the scene",
                NGX_DLSS_GET_OPTIMAL_SETTINGS(m_state->parameters, static_cast<unsigned int>(pictureSize.width),
                                              static_cast<unsigned int>(pictureSize.height), names.quality, &width, &height,
                                              &unusedSize, &unusedSize, &unusedSize, &unusedSize, &unusedSharpness));
            !asked.has_value())
            return std::unexpected(asked.error());

        const std::string_view presetName = DLSSPresetNames[static_cast<std::size_t>(preset)];
        if (width == 0 || height == 0)
            return std::unexpected(std::format("DLSS does not offer the preset {}", presetName));

        m_state->preset = preset;
        m_state->pictureSize = pictureSize;
        m_state->sceneSize = Platform::WindowSize{.width = static_cast<int>(width), .height = static_cast<int>(height)};
        Log::Write(LogCategory::Renderer, LogLevel::Info, "DLSS {} with the {} model: from {} x {} to {} x {}", presetName,
                   DLSSModelNames[static_cast<std::size_t>(model)], width, height, pictureSize.width, pictureSize.height);

        return m_state->sceneSize;
    }

    void DLSSUpscaler::ReleaseMemory() noexcept
    {
        m_state->ReleaseFeature();
    }

    std::expected<void, std::string> DLSSUpscaler::Record(ID3D12GraphicsCommandList* commandList, const UpscalerFrame& frame)
    {
        if (m_state->feature == nullptr)
        {
            if (const auto created = m_state->CreateFeature(commandList); !created.has_value())
                return created;
        }

        NVSDK_NGX_D3D12_DLSS_Eval_Params description{};
        description.Feature.pInColor = frame.color;
        description.Feature.pInOutput = frame.output;
        description.pInDepth = frame.depth;
        description.pInMotionVectors = frame.motion;
        description.InJitterOffsetX = frame.jitter.x;
        description.InJitterOffsetY = frame.jitter.y;
        description.InRenderSubrectDimensions.Width = static_cast<unsigned int>(frame.sceneSize.width);
        description.InRenderSubrectDimensions.Height = static_cast<unsigned int>(frame.sceneSize.height);
        description.InReset = frame.isFirst ? 1 : 0;

        // Our motion is counted in parts of the picture, DLSS wants pixels.
        description.InMVScaleX = static_cast<float>(frame.sceneSize.width);
        description.InMVScaleY = static_cast<float>(frame.sceneSize.height);
        description.InFrameTimeDeltaInMsec = frame.millisecondsSinceLastFrame;

        return CheckNGXResult("DLSS",
                              NGX_D3D12_EVALUATE_DLSS_EXT(commandList, m_state->feature, m_state->parameters, &description));
    }
}
