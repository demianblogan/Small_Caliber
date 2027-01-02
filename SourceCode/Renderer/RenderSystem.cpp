#include "Renderer/RenderSystem.h"

#include "Core/Files/BinaryFile.h"
#include "Core/Logging/Log.h"
#include "Core/Profiling/Profiler.h"
#include "Core/Time/Clock.h"
#include "Renderer/Camera.h"
#include "Renderer/CommandQueue.h"
#include "Renderer/DLSSUpscaler.h"
#include "Renderer/DebugInterfaceRenderer.h"
#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/DirectXError.h"
#include "Renderer/DrawList.h"
#include "Renderer/FSRUpscaler.h"
#include "Renderer/FlameNoise.h"
#include "Renderer/GPUTimer.h"
#include "Renderer/GraphicsPipeline.h"
#include "Renderer/Grass.h"
#include "Renderer/GrassPlants.h"
#include "Renderer/Ground.h"
#include "Renderer/ImageData.h"
#include "Renderer/Jitter.h"
#include "Renderer/Mesh.h"
#include "Renderer/Model.h"
#include "Renderer/PictureCapture.h"
#include "Renderer/RenderGraph.h"
#include "Renderer/RenderTexture.h"
#include "Renderer/ResourceUploader.h"
#include "Renderer/ScreenArea.h"
#include "Renderer/ShadowTiles.h"
#include "Renderer/SunView.h"
#include "Renderer/SwapChain.h"
#include "Renderer/Texture.h"
#include "Renderer/TrackMap.h"
#include "Renderer/UploadBuffer.h"
#include "Renderer/Water.h"
#include "Renderer/WaterSurface.h"
#include "Renderer/Wind.h"

#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <optional>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

namespace SmallCaliber::Renderer
{
    using namespace Core;
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // While the video card draws one frame, the processor prepares the next.
        constexpr std::size_t FramesInFlight = 2;

        // In linear numbers. Seen only where the scene has nothing. The curve ACES makes the color (60, 110, 160) of it.
        constexpr std::array BackgroundColor{0.0505f, 0.1168f, 0.2344f, 1.0f};

        // Of the scene before the tone mapping. Light can be much brighter than the white of the screen, and these numbers
        // reach up to 65000 in the same four bytes per pixel that an ordinary picture has.
        constexpr DXGI_FORMAT SceneFormat = DXGI_FORMAT_R11G11B10_FLOAT;

        // Of fire and smoke alone. They need an alpha, which says how much of the scene they hide.
        constexpr DXGI_FORMAT SoftEffectFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;

        // Pixels at a side of the shadow map. In the usual picture one of them is about 3 cm of the ground.
        constexpr int ShadowMapSize = 2048;

        // Every pixel of the small map tells the highest point of a square with that many pixels of the shadow map at a side,
        // see ShadowTiles.hlsl. The same number is in Lighting.hlsli.
        constexpr int ShadowTileSize = 16;
        constexpr int ShadowTileCount = ShadowMapSize / ShadowTileSize;  // At a side
        constexpr DXGI_FORMAT ShadowTilesFormat = DXGI_FORMAT_R16_UNORM; // Holds the numbers of the shadow map exactly

        // Of the shadows of clouds, which have no sharp edges: one pixel is about half a meter.
        constexpr int CloudMapSize = 128;
        constexpr DXGI_FORMAT CloudMapFormat = DXGI_FORMAT_R16_UNORM;

        // The visible part of the sky and the distance from the camera, see AmbientOcclusion.hlsl.
        constexpr DXGI_FORMAT OcclusionFormat = DXGI_FORMAT_R16G16_FLOAT;

        // How far every pixel has moved, see Motion.hlsl.
        constexpr DXGI_FORMAT MotionFormat = DXGI_FORMAT_R16G16_FLOAT;

        // Of the picture that the TAA keeps for the next frame. The three small numbers of SceneFormat are too rough: the old
        // color would stop a little before the new one, and trails would stay.
        constexpr DXGI_FORMAT HistoryFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;

        // With the TAA, textures are read from larger copies than the size in the picture asks for: half a step of the mip
        // levels. Several frames together show more details than one, and the flicker of fine patterns is smoothed.
        constexpr float TemporalTextureBias = -0.5f;

        // The same for FSR and DLSS, as their manuals ask. It comes on top of the difference between the sizes of the scene
        // and the picture.
        constexpr float UpscalerTextureBias = -1.0f;

        // How far the light of the sun spreads, at a softness of 100 %. The real sun has a quarter of a degree, but then the
        // edges would hardly look soft from the height of the camera.
        constexpr float SunSpread = glm::radians(1.5f);

        // The places in the list of CreatePipelines().
        enum class PipelineKind
        {
            Shadow,
            ShadowTiles,
            CloudMap,
            MeshDepth,
            GroundDepth,
            GrassDepth,
            Motion,
            GroundMotion,
            GrassMotion,
            TapeMotion,
            AmbientOcclusion,
            AmbientOcclusionBlur,
            Mesh,
            Ground,
            Grass,
            Water,
            SurfaceMark,
            Debris,
            Puff,
            Flame,
            FireBall,
            SoftEffects,
            Glow,
            Beacon,
            TransparentMesh,
            Tape,
            TapeOverScene,
            TemporalAntiAliasing,
            BloomFlame,
            BloomLight,
            BloomBlur,
            ToneMapping,
            Mark,
            TrackPrint,
        };

        std::expected<std::vector<GraphicsPipeline>, std::string> CreatePipelines(ID3D12Device* device)
        {
            const std::array descriptions{
                GraphicsPipelineDescription{
                    .shaderName = "Shadow",
                    .inputLayout = Mesh::GetInputLayout(MeshDetail::ShapeOnly),
                    .depthFormat = RenderTexture::SmallDepthFormat,
                },
                GraphicsPipelineDescription{.shaderName = "ShadowTiles", .renderTargetFormat = ShadowTilesFormat},
                GraphicsPipelineDescription{.shaderName = "CloudMap", .renderTargetFormat = CloudMapFormat},
                // For half transparent meshes, too: first their depth, so that of each only the side next to the camera is
                // seen.
                GraphicsPipelineDescription{
                    .shaderName = "Shadow",
                    .inputLayout = Mesh::GetInputLayout(MeshDetail::ShapeOnly),
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{.shaderName = "GroundDepth", .depthFormat = RenderTexture::DepthFormat},
                GraphicsPipelineDescription{.shaderName = "GrassDepth", .depthFormat = RenderTexture::DepthFormat},
                GraphicsPipelineDescription{
                    .shaderName = "Motion",
                    .inputLayout = Mesh::GetInputLayout(MeshDetail::ShapeOnly),
                    .renderTargetFormat = MotionFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "GroundMotion",
                    .renderTargetFormat = MotionFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "GrassMotion",
                    .renderTargetFormat = MotionFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "TapeMotion",
                    .isDepthKnown = true,
                    .renderTargetFormat = MotionFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{.shaderName = "AmbientOcclusion", .renderTargetFormat = OcclusionFormat},
                GraphicsPipelineDescription{.shaderName = "AmbientOcclusionBlur", .renderTargetFormat = OcclusionFormat},
                GraphicsPipelineDescription{
                    .shaderName = "Mesh",
                    .inputLayout = Mesh::GetInputLayout(MeshDetail::Full),
                    .isDepthKnown = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "Ground",
                    .isDepthKnown = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "Grass",
                    .isDepthKnown = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "Water",
                    .isTransparent = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "SurfaceMark",
                    .isTransparent = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "Debris",
                    .isTransparent = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "Puff", .isTransparent = true, .renderTargetFormat = SoftEffectFormat},
                GraphicsPipelineDescription{.shaderName = "Flame", .isGlowing = true, .renderTargetFormat = SoftEffectFormat},
                GraphicsPipelineDescription{.shaderName = "Glow", .isGlowing = true, .renderTargetFormat = SoftEffectFormat},
                GraphicsPipelineDescription{.shaderName = "SoftEffects", .isGlowing = true, .renderTargetFormat = SceneFormat},
                GraphicsPipelineDescription{
                    .shaderName = "Glow",
                    .isGlowing = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                GraphicsPipelineDescription{
                    .shaderName = "Beacon",
                    .isGlowing = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                // Half transparent, after its MeshDepth.
                GraphicsPipelineDescription{
                    .shaderName = "Mesh",
                    .inputLayout = Mesh::GetInputLayout(MeshDetail::Full),
                    .isTransparent = true,
                    .isDepthKnown = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                // A part of the scene, so it has the targets of the meshes.
                GraphicsPipelineDescription{
                    .shaderName = "Tape",
                    .isTransparent = true,
                    .renderTargetFormat = SceneFormat,
                    .depthFormat = RenderTexture::DepthFormat,
                },
                // The same after FSR or DLSS. The depth is not a target there: it may have another size.
                GraphicsPipelineDescription{.shaderName = "Tape", .isTransparent = true, .renderTargetFormat = SceneFormat},
                GraphicsPipelineDescription{.shaderName = "TemporalAntiAliasing", .renderTargetFormat = HistoryFormat},
                // Without a depth of its own: the target is much smaller than the scene.
                GraphicsPipelineDescription{.shaderName = "FlameBloom", .isGlowing = true, .renderTargetFormat = SceneFormat},
                GraphicsPipelineDescription{.shaderName = "Glow", .isGlowing = true, .renderTargetFormat = SceneFormat},
                GraphicsPipelineDescription{.shaderName = "BloomBlur", .renderTargetFormat = SceneFormat},
                GraphicsPipelineDescription{.shaderName = "ToneMapping", .renderTargetFormat = SwapChain::Format},
                GraphicsPipelineDescription{
                    .shaderName = "Mark", .isTransparent = true, .renderTargetFormat = SwapChain::Format},
                GraphicsPipelineDescription{
                    .shaderName = "TrackPrint",
                    .hasCoverageByChannel = true,
                    .renderTargetFormat = TrackMap::Format,
                },
            };

            std::vector<GraphicsPipeline> pipelines;
            for (const GraphicsPipelineDescription& description : descriptions)
            {
                std::expected<GraphicsPipeline, std::string> pipeline = GraphicsPipeline::Create(device, description);
                if (!pipeline.has_value())
                    return std::unexpected(pipeline.error());

                pipelines.push_back(std::move(*pipeline));
            }

            return pipelines;
        }

        // Fills the list of the shader and returns how many there are.
        void WriteShockWaves(std::span<const ShockWave> waves, float time, GroundConstants& constants)
        {
            const std::size_t count = std::min(waves.size(), MaxBlastCount);
            for (std::size_t index = 0; index < count; ++index)
            {
                const ShockWave& wave = waves[index];
                constants.blasts[index] = glm::vec4(wave.place, time - wave.age, wave.power);
                constants.blastDirections[index] = glm::vec4(wave.direction, 0.0f, 0.0f);
            }
            constants.blastCount = static_cast<std::uint32_t>(count);
        }

        // What the shaders of everything that takes light need.
        struct LightConstants
        {
            CameraConstants camera;
            SunConstants sun;
            OcclusionConstants occlusion;
        };

        // Of the picture of fire and smoke: half of the picture on the screen. An upscaler may draw the scene so small already
        // that even smaller flames would lose their shape.
        Platform::WindowSize CalculateSoftEffectSize(Platform::WindowSize sceneSize, Platform::WindowSize pictureSize)
        {
            return Platform::WindowSize{.width = std::min(sceneSize.width, (pictureSize.width + 1) / 2),
                                        .height = std::min(sceneSize.height, (pictureSize.height + 1) / 2)};
        }

        // Rounded up, so that the last row and column are covered, too.
        Platform::WindowSize CalculateHalfSize(Platform::WindowSize size)
        {
            return Platform::WindowSize{.width = (size.width + 1) / 2, .height = (size.height + 1) / 2};
        }

        // What a frame needs for itself, because the previous one may still be in work.
        struct Frame
        {
            // The memory of the recorded commands. It may be cleared only when the card has run them.
            ComPtr<ID3D12CommandAllocator> commandAllocator;

            // Where the things of the frame are.
            UploadBuffer instances;
            UploadBuffer usedShadowTiles;
            UploadBuffer marks;
            UploadBuffer surfaceMarks;
            UploadBuffer debris;
            UploadBuffer puffs;
            UploadBuffer flames;
            UploadBuffer glows;
            UploadBuffer beacons;
            UploadBuffer tape;
            UploadBuffer sky;
            UploadBuffer ground;
            UploadBuffer grassTiles;
            UploadBuffer trackPrints;
            UploadBuffer waterPushes;

            // The card is done with the frame when the fence reaches this value.
            std::uint64_t fenceValue = 0;
        };

        // What FSR or DLSS was started for. If anything of it changes, it has to be started anew.
        struct UpscalerChoice
        {
            AntiAliasing kind = AntiAliasing::Off; // Off for none of them
            Platform::WindowSize pictureSize;
            FSRPreset FSRQuality = FSRPreset::NativeAA;
            DLSSPreset DLSSQuality = DLSSPreset::DLAA;
            DLSSModel DLSSNetwork = DLSSModel::Convolutional;

            bool operator==(const UpscalerChoice&) const = default;
        };
    }

    struct RenderSystem::State
    {
        Device device;
        CommandQueue commandQueue;
        SwapChain swapChain;
        DescriptorHeap descriptorHeap;
        std::vector<GraphicsPipeline> pipelines; // PipelineKind is an index in this list
        GrassPlants grassPlants;
        GPUTimer timer;

        RenderGraph renderGraph{FramesInFlight}; // After the descriptor heap, whose address it keeps

        std::array<Frame, FramesInFlight> frames;
        std::size_t frameIndex = 0;
        ComPtr<ID3D12GraphicsCommandList> commandList;
        std::uint32_t frameNumber = 0;
        FrameStatistics statistics;
        std::vector<PassTime> passTimes;
        ImageData hiddenPicture;           // Only during TakePicture()
        std::filesystem::path picturePath; // Where to save the next frame, usually empty
        bool isFrameHidden = false;        // Only during TakePicture()

        // Created last, because they keep the address of the descriptor heap.
        std::unique_ptr<DebugInterfaceRenderer> debugInterface;
        std::vector<Texture> interfacePictures;
        std::vector<Model> models;                // ModelHandle is an index in this list and in the next one
        std::vector<ModelParts> modelParts;       // One for each of the models
        std::optional<Ground> ground;             // Empty until the game has chosen one
        std::optional<Grass> grass;               // Belongs to the ground
        std::optional<Water> water;               // The same, empty if there is none
        std::optional<TrackMap> trackMap;         // The same
        std::optional<WaterSurface> waterSurface; // For all levels, empty only at first
        std::optional<Texture> flameNoise;        // The same

        // The glows of the scene in this frame: first the balls of fire, which belong to the soft effects, then the others.
        std::vector<Glow> sortedGlows;
        std::size_t fireBallCount = 0;
        std::optional<WindState> lastWind; // Of the last frame, empty before the first one
        DrawList drawList;                 // Kept between frames: it remembers where everything was

        // Of the camera in the last frame, without the jitter. Empty before the first frame.
        SunView sunView; // Of the frame in work

        // What the frame really uses: TAA instead of FSR or DLSS if that does not work on this computer.
        AntiAliasing antiAliasing = AntiAliasing::Off;

        // Smaller than the picture with most presets of FSR and DLSS.
        Platform::WindowSize sceneSize;

        AntiAliasingSupport support;
        UpscalerChoice upscalerChoice;
        Platform::WindowSize upscaledSceneSize; // For this choice
        bool isFirstUpscaledFrame = false;

        // Only while it is used, because it takes much memory.
        std::optional<FSRUpscaler> fsrUpscaler;

        // Stays after its first use, because starting it takes long. Without a preset it takes little memory.
        std::optional<DLSSUpscaler> dlssUpscaler;

        TimePoint lastFrameStart = Clock::now();
        Duration timeSinceLastFrame{};

        State(Device newDevice, CommandQueue newCommandQueue, SwapChain newSwapChain, DescriptorHeap newDescriptorHeap,
              std::vector<GraphicsPipeline> newPipelines, GrassPlants newGrassPlants, GPUTimer newTimer)
            : device(std::move(newDevice))
            , commandQueue(std::move(newCommandQueue))
            , swapChain(std::move(newSwapChain))
            , descriptorHeap(std::move(newDescriptorHeap))
            , pipelines(std::move(newPipelines))
            , grassPlants(std::move(newGrassPlants))
            , timer(std::move(newTimer))
        {}

        State(const State&) = delete;
        State& operator=(const State&) = delete;

        ~State()
        {
            // The card may still use what is destroyed next.
            if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                Log::Write(LogCategory::Renderer, LogLevel::Warning, "{}", waited.error());
        }

        std::expected<void, std::string> CreateCommandLists()
        {
            for (std::size_t index = 0; index < frames.size(); ++index)
            {
                ComPtr<ID3D12CommandAllocator>& allocator = frames[index].commandAllocator;
                const HRESULT result =
                    device.GetDevice()->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator));
                if (FAILED(result))
                    return std::unexpected(DescribeFailure("CreateCommandAllocator", result));

                allocator->SetName(std::format(L"Commands of frame {}", index).c_str());
            }

            // CreateCommandList1 makes a closed list, ready for the Reset() at the start of every frame.
            const HRESULT result = device.GetDevice()->CreateCommandList1(
                0, D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&commandList));
            if (FAILED(result))
                return std::unexpected(DescribeFailure("CreateCommandList1", result));

            commandList->SetName(L"Main command list");

            return {};
        }

        std::expected<ModelHandle, std::string> AddModel(ModelData data, std::string_view name)
        {
            std::expected<ResourceUploader, std::string> uploader = ResourceUploader::Create(device);
            if (!uploader.has_value())
                return std::unexpected(uploader.error());

            ModelParts parts = CollectModelParts(data);
            std::expected<Model, std::string> model =
                Model::Create(device.GetDevice(), *uploader, descriptorHeap, std::move(data), name);
            if (!model.has_value())
                return std::unexpected(model.error());

            if (const auto uploaded = uploader->Finish(commandQueue); !uploaded.has_value())
                return std::unexpected(uploaded.error());

            models.push_back(std::move(*model));
            modelParts.push_back(std::move(parts));

            return ModelHandle{.index = static_cast<std::uint32_t>(models.size() - 1)};
        }

        std::expected<void, std::string> RemoveModels()
        {
            // The frames in work still use them.
            if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                return waited;

            models.clear();
            modelParts.clear();
            drawList = DrawList{}; // Nothing of the next level has been anywhere before

            return {};
        }

        // What grows and flows on the ground.
        struct GroundCover
        {
            Grass grass;
            std::optional<Water> water;
            TrackMap trackMap;
        };

        std::expected<GroundCover, std::string> CreateGroundCover(ResourceUploader& uploader, const GroundLayout& layout)
        {
            std::expected<Grass, std::string> createdGrass = Grass::Create(uploader, layout);
            if (!createdGrass.has_value())
                return std::unexpected(createdGrass.error());

            std::optional<Water> createdWater;
            if (!layout.streams.empty())
            {
                std::expected<Water, std::string> result =
                    Water::Create(device.GetDevice(), uploader, descriptorHeap, layout.streams);
                if (!result.has_value())
                    return std::unexpected(result.error());

                createdWater = std::move(*result);
            }

            std::expected<TrackMap, std::string> createdTrackMap = TrackMap::Create(device, descriptorHeap, layout.mapSize);
            if (!createdTrackMap.has_value())
                return std::unexpected(createdTrackMap.error());

            return GroundCover{
                .grass = std::move(*createdGrass), .water = std::move(createdWater), .trackMap = std::move(*createdTrackMap)};
        }

        void SetGroundCover(GroundCover cover)
        {
            trackMap = std::move(cover.trackMap);
            grass = std::move(cover.grass);
            water = std::move(cover.water);
            waterSurface->Erase();
        }

        std::expected<void, std::string> SetGround(const GroundData& data)
        {
            // The frames in work still use the old one.
            if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                return waited;

            std::expected<ResourceUploader, std::string> uploader = ResourceUploader::Create(device);
            if (!uploader.has_value())
                return std::unexpected(uploader.error());

            std::expected<Ground, std::string> created = Ground::Create(device.GetDevice(), *uploader, descriptorHeap, data);
            if (!created.has_value())
                return std::unexpected(created.error());

            std::expected<GroundCover, std::string> cover = CreateGroundCover(*uploader, data.layout);
            if (!cover.has_value())
                return std::unexpected(cover.error());

            if (const auto uploaded = uploader->Finish(commandQueue); !uploaded.has_value())
                return uploaded;

            ground = std::move(*created);
            SetGroundCover(std::move(*cover));

            return {};
        }

        std::expected<void, std::string> SetGroundLayout(const GroundLayout& layout)
        {
            assert(ground.has_value());

            // The frames in work still use the old one.
            if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                return waited;

            std::expected<ResourceUploader, std::string> uploader = ResourceUploader::Create(device);
            if (!uploader.has_value())
                return std::unexpected(uploader.error());

            std::expected<Ground::Shape, std::string> shape =
                Ground::CreateShape(device.GetDevice(), *uploader, descriptorHeap, layout);
            if (!shape.has_value())
                return std::unexpected(shape.error());

            std::expected<GroundCover, std::string> cover = CreateGroundCover(*uploader, layout);
            if (!cover.has_value())
                return std::unexpected(cover.error());

            if (const auto uploaded = uploader->Finish(commandQueue); !uploaded.has_value())
                return uploaded;

            ground->SetShape(std::move(*shape));
            SetGroundCover(std::move(*cover));

            return {};
        }

        std::expected<void, std::string> UpdateGroundMap(const ImageData& part, glm::ivec2 firstPixel, const ImageData& whole)
        {
            assert(ground.has_value() && grass.has_value());

            // The frames in work still read the texture.
            if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                return waited;

            std::expected<ResourceUploader, std::string> uploader = ResourceUploader::Create(device);
            if (!uploader.has_value())
                return std::unexpected(uploader.error());
            if (const auto updated = ground->UpdateMap(*uploader, CreateTextureData(part, ColorSpace::Linear), firstPixel);
                !updated.has_value())
                return updated;
            if (const auto uploaded = uploader->Finish(commandQueue); !uploaded.has_value())
                return uploaded;

            grass->FindTiles(whole, ground->GetMapSize());

            return {};
        }

        // Makes the chosen upscaler ready or releases the last one, and decides what the frame uses.
        std::expected<void, std::string> PrepareAntiAliasing(const Scene& scene)
        {
            const Platform::WindowSize size = swapChain.GetSize();
            antiAliasing = support.IsAvailable(scene.antiAliasing) ? scene.antiAliasing : AntiAliasing::TAA;
            sceneSize = size;
            isFirstUpscaledFrame = false;

            UpscalerChoice choice;
            if (antiAliasing == AntiAliasing::FSR)
                choice = UpscalerChoice{.kind = AntiAliasing::FSR, .pictureSize = size, .FSRQuality = scene.FSRQuality};
            else if (antiAliasing == AntiAliasing::DLSS)
                choice = UpscalerChoice{.kind = AntiAliasing::DLSS,
                                        .pictureSize = size,
                                        .DLSSQuality = scene.DLSSQuality,
                                        .DLSSNetwork = scene.DLSSNetwork};

            if (choice != upscalerChoice)
            {
                // The frames in work still use the old one.
                if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                    return waited;

                fsrUpscaler.reset();
                if (dlssUpscaler.has_value())
                    dlssUpscaler->ReleaseMemory();
                upscalerChoice = UpscalerChoice{};

                if (choice.kind != AntiAliasing::Off)
                {
                    const std::expected<Platform::WindowSize, std::string> started =
                        choice.kind == AntiAliasing::FSR ? StartFSR(choice) : StartDLSS(choice);
                    if (!started.has_value())
                    {
                        StopUsingUpscaler(started.error());
                        antiAliasing = AntiAliasing::TAA;
                        return {};
                    }

                    upscalerChoice = choice;
                    upscaledSceneSize = *started;
                    isFirstUpscaledFrame = true;
                }
            }

            if (IsUpscalerUsed())
                sceneSize = upscaledSceneSize;

            return {};
        }

        // Both return how large the scene has to be.

        std::expected<Platform::WindowSize, std::string> StartFSR(const UpscalerChoice& choice)
        {
            const Platform::WindowSize size = CalculateSceneSize(choice.FSRQuality, choice.pictureSize);
            std::expected<FSRUpscaler, std::string> created =
                FSRUpscaler::Create(device.GetDevice(), size, choice.pictureSize);
            if (!created.has_value())
                return std::unexpected(created.error());

            fsrUpscaler = std::move(*created);

            return size;
        }

        std::expected<Platform::WindowSize, std::string> StartDLSS(const UpscalerChoice& choice)
        {
            if (!dlssUpscaler.has_value())
            {
                std::expected<DLSSUpscaler, std::string> created = DLSSUpscaler::Create(device.GetDevice());
                if (!created.has_value())
                    return std::unexpected(created.error());

                dlssUpscaler = std::move(*created);
            }

            return dlssUpscaler->SetPreset(choice.DLSSQuality, choice.DLSSNetwork, choice.pictureSize);
        }

        [[nodiscard]] bool IsUpscalerUsed() const noexcept
        {
            return antiAliasing == AntiAliasing::FSR || antiAliasing == AntiAliasing::DLSS;
        }

        // The game goes on without the one that the frame uses.
        void StopUsingUpscaler(const std::string& failure)
        {
            Log::Write(LogCategory::Renderer, LogLevel::Warning, "{} does not work, TAA takes its place: {}",
                       AntiAliasingNames[static_cast<std::size_t>(antiAliasing)], failure);
            if (antiAliasing == AntiAliasing::DLSS)
                support.isDLSSAvailable = false;
            else
                support.isFSRAvailable = false;
        }

        // Finds out which of them certainly do not work on this computer.
        void CheckAntiAliasingSupport()
        {
            const auto checked = DLSSUpscaler::CheckVideoCard(device.GetFactory(), device.GetDevice());
            support.isDLSSAvailable = checked.has_value();
            if (!checked.has_value())
                Log::Write(LogCategory::Renderer, LogLevel::Info, "No DLSS: {}", checked.error());
        }

        void BindPipeline(PipelineKind kind) const
        {
            pipelines[static_cast<std::size_t>(kind)].Bind(commandList.Get());
        }

        // For figures whose shader makes two triangles out of every element of the buffer.
        void DrawRectangles(PipelineKind pipeline, const UploadBuffer& buffer, std::size_t count,
                            const CameraConstants& cameraConstants) const
        {
            DrawRectangles(pipeline, buffer.GetAddress(), count, cameraConstants);
        }

        void DrawRectangles(PipelineKind pipeline, D3D12_GPU_VIRTUAL_ADDRESS elements, std::size_t count,
                            const CameraConstants& cameraConstants) const
        {
            if (count == 0)
                return;

            constexpr UINT VertexCount = 6;
            BindPipeline(pipeline);
            GraphicsPipeline::SetConstants(commandList.Get(), cameraConstants);
            GraphicsPipeline::SetInstances(commandList.Get(), elements);
            commandList->DrawInstanced(VertexCount, static_cast<UINT>(count), 0, 0);
        }

        // The edges of the tape are smooth by themselves, so it is drawn with the steady camera, without the jitter.
        void DrawTape(PipelineKind pipeline, const Scene& scene, const CameraConstants& steadyCamera,
                      const TapeConstants& constants = {}) const
        {
            if (scene.tape.empty())
                return;

            BindPipeline(pipeline);
            GraphicsPipeline::SetConstants(commandList.Get(), constants);
            DrawRectangles(pipeline, frames[frameIndex].tape, scene.tape.size(), steadyCamera);
        }

        // The pipeline and the instances must be bound. The range tells whose picture it is.
        void DrawBatches(InstanceRange DrawBatch::* range, MeshDetail detail) const
        {
            for (const DrawBatch& batch : drawList.batches)
                if ((batch.*range).count > 0)
                    models[batch.model].Draw(commandList.Get(), batch, batch.*range, detail);
        }

        // Without light.
        void DrawShapes(PipelineKind pipeline, const CameraConstants& cameraConstants) const
        {
            BindPipeline(pipeline);
            GraphicsPipeline::SetConstants(commandList.Get(), cameraConstants);
            GraphicsPipeline::SetInstances(commandList.Get(), frames[frameIndex].instances.GetAddress());
            GraphicsPipeline::SetGround(commandList.Get(), frames[frameIndex].ground.GetAddress());
            DrawBatches(pipeline == PipelineKind::Shadow ? &DrawBatch::seenBySun : &DrawBatch::seenByCamera,
                        MeshDetail::ShapeOnly);
        }

        // Both need the pipeline and the constants of the camera and of the light.

        void DrawGround() const
        {
            GraphicsPipeline::SetGround(commandList.Get(), frames[frameIndex].ground.GetAddress());
            ground->Draw(commandList.Get());
        }

        void DrawGrass() const
        {
            if (grass->GetSeenTiles().empty())
                return;

            GraphicsPipeline::SetGround(commandList.Get(), frames[frameIndex].ground.GetAddress());
            GraphicsPipeline::SetInstances(commandList.Get(), grassPlants.GetAddress());
            grass->Draw(commandList.Get());
        }

        // The depth of the ground and of its grass, with or without their motion. After the things that stand on it: what they
        // hide is not drawn. In the same way the grass hides the ground.
        void DrawGroundShape(PipelineKind grassPipeline, PipelineKind groundPipeline,
                             const CameraConstants& cameraConstants) const
        {
            if (!ground.has_value())
                return;

            BindPipeline(grassPipeline);
            GraphicsPipeline::SetConstants(commandList.Get(), cameraConstants);
            DrawGrass();

            BindPipeline(groundPipeline);
            GraphicsPipeline::SetConstants(commandList.Get(), cameraConstants);
            DrawGround();
        }

        void DrawCloudMap(const SunConstants& sunConstants) const
        {
            constexpr UINT VertexCount = 3;
            BindPipeline(PipelineKind::CloudMap);
            GraphicsPipeline::SetConstants(commandList.Get(), sunConstants);
            GraphicsPipeline::SetSky(commandList.Get(), frames[frameIndex].sky.GetAddress());
            commandList->DrawInstanced(VertexCount, 1, 0, 0);
        }

        // For passes over the whole picture.
        template <typename Constants>
        void DrawPicture(PipelineKind pipeline, const Constants& constants) const
        {
            constexpr UINT VertexCount = 3;
            BindPipeline(pipeline);
            GraphicsPipeline::SetConstants(commandList.Get(), constants);
            commandList->DrawInstanced(VertexCount, 1, 0, 0);
        }

        void BindLitPipeline(PipelineKind pipeline, const LightConstants& light) const
        {
            BindPipeline(pipeline);
            GraphicsPipeline::SetConstants(commandList.Get(), light.camera);
            GraphicsPipeline::SetConstants(commandList.Get(), light.sun);
            GraphicsPipeline::SetConstants(commandList.Get(), light.occlusion);
            GraphicsPipeline::SetSky(commandList.Get(), frames[frameIndex].sky.GetAddress());
        }

        // Everything that takes light and is not soft, in linear numbers.
        void DrawScene(const Scene& scene, const LightConstants& light) const
        {
            const auto bindPipeline = [&](PipelineKind pipeline) { BindLitPipeline(pipeline, light); };

            bindPipeline(PipelineKind::Mesh);
            GraphicsPipeline::SetInstances(commandList.Get(), frames[frameIndex].instances.GetAddress());
            GraphicsPipeline::SetGround(commandList.Get(), frames[frameIndex].ground.GetAddress());
            DrawBatches(&DrawBatch::seenByCamera, MeshDetail::Full);

            if (ground.has_value())
            {
                bindPipeline(PipelineKind::Ground);
                DrawGround();
                bindPipeline(PipelineKind::Grass);
                DrawGrass();
            }

            // Over the bed and everything that stands in it.
            if (water.has_value())
            {
                bindPipeline(PipelineKind::Water);
                GraphicsPipeline::SetGround(commandList.Get(), frames[frameIndex].ground.GetAddress());
                water->Draw(commandList.Get());
            }

            bindPipeline(PipelineKind::SurfaceMark);
            GraphicsPipeline::SetGround(commandList.Get(), frames[frameIndex].ground.GetAddress());
            DrawRectangles(PipelineKind::SurfaceMark, frames[frameIndex].surfaceMarks, scene.surfaceMarks.size(),
                           light.camera);
            bindPipeline(PipelineKind::Debris);
            DrawRectangles(PipelineKind::Debris, frames[frameIndex].debris, scene.debris.size(), light.camera);
        }

        // Where DrawSoftEffects() draws.
        [[nodiscard]] ScreenArea FindSoftEffectArea(const Scene& scene, const glm::mat4& viewProjection) const
        {
            // The squares stand in front of their things, and a flame leans with the wind.
            constexpr float PuffRoom = 1.7f;
            constexpr float FlameRoom = 1.5f;
            constexpr float BallLift = 0.4f;

            ScreenArea area;
            for (const Puff& puff : scene.puffs)
                area.Add(viewProjection, puff.position, puff.radius * PuffRoom);
            for (const Flame& flame : scene.flames)
            {
                float lean = 0.0f;
                for (const glm::vec2& side : flame.spine)
                    lean = std::max(lean, glm::length(side));
                area.Add(viewProjection, flame.position, (flame.height * 1.2f + flame.radius * 1.5f + lean) * FlameRoom);
            }
            for (const Glow& ball : sortedGlows | std::views::take(fireBallCount))
                area.Add(viewProjection, ball.position, glm::length(glm::vec2(ball.halfLength, ball.halfWidth)) + BallLift);

            return area;
        }

        // Smoke, flames and the balls of explosions, into a picture of their own. They fill large parts of the screen and lie
        // over each other, so they cost more than all the rest of a battle.
        void DrawSoftEffects(const Scene& scene, const LightConstants& light, const GlowConstants& constants) const
        {
            BindLitPipeline(PipelineKind::Puff, light);
            GraphicsPipeline::SetConstants(commandList.Get(), constants);
            DrawRectangles(PipelineKind::Puff, frames[frameIndex].puffs, scene.puffs.size(), light.camera);

            BindLitPipeline(PipelineKind::Flame, light);
            GraphicsPipeline::SetConstants(commandList.Get(), constants);
            GraphicsPipeline::SetGround(commandList.Get(), frames[frameIndex].ground.GetAddress());
            DrawRectangles(PipelineKind::Flame, frames[frameIndex].flames, scene.flames.size(), light.camera);

            BindLitPipeline(PipelineKind::FireBall, light);
            GraphicsPipeline::SetConstants(commandList.Get(), constants);
            DrawRectangles(PipelineKind::FireBall, frames[frameIndex].glows, fireBallCount, light.camera);
        }

        // What is seen over the smoke: sparks and flashes, whose thin lines need every pixel, signs and half transparent
        // things.
        void DrawSceneOverSmoke(const Scene& scene, const LightConstants& light) const
        {
            const auto bindPipeline = [&](PipelineKind pipeline) { BindLitPipeline(pipeline, light); };

            bindPipeline(PipelineKind::Glow);
            GraphicsPipeline::SetConstants(commandList.Get(), GlowConstants{});
            DrawRectangles(PipelineKind::Glow, frames[frameIndex].glows.GetAddress() + fireBallCount * sizeof(Glow),
                           sortedGlows.size() - fireBallCount, light.camera);
            bindPipeline(PipelineKind::Beacon);
            DrawRectangles(PipelineKind::Beacon, frames[frameIndex].beacons, scene.beacons.size(), light.camera);

            // Last, over everything that is seen through them.
            if (std::ranges::none_of(drawList.batches, [](const DrawBatch& batch) { return batch.transparent.count > 0; }))
                return;

            for (const PipelineKind pipeline : {PipelineKind::MeshDepth, PipelineKind::TransparentMesh})
            {
                bindPipeline(pipeline);
                GraphicsPipeline::SetInstances(commandList.Get(), frames[frameIndex].instances.GetAddress());
                GraphicsPipeline::SetGround(commandList.Get(), frames[frameIndex].ground.GetAddress());
                DrawBatches(&DrawBatch::transparent,
                            pipeline == PipelineKind::TransparentMesh ? MeshDetail::Full : MeshDetail::ShapeOnly);
            }
        }

        // Draws fire and smoke into a smaller picture and lays it over the scene.
        void AddSoftEffectPasses(const Scene& scene, const glm::mat4& viewProjection,
                                 const std::function<LightConstants()>& getLight, std::vector<GraphTexture> inputs,
                                 GraphTexture sceneColor, GraphTexture sceneDepth, Platform::WindowSize pictureSize)
        {
            const std::optional<ScreenArea::Rectangle> area = FindSoftEffectArea(scene, viewProjection).FindPixels(sceneSize);
            if (!area.has_value())
                return;

            const Platform::WindowSize size = CalculateSoftEffectSize(sceneSize, pictureSize);
            const glm::vec2 depthScale(static_cast<float>(sceneSize.width) / static_cast<float>(size.width),
                                       static_cast<float>(sceneSize.height) / static_cast<float>(size.height));
            const GraphTexture effects = renderGraph.AddTexture("Soft effects", {.size = size, .format = SoftEffectFormat});

            inputs.push_back(sceneDepth);
            renderGraph.AddPass({.name = "Fire and smoke", .colorTarget = effects, .inputs = std::move(inputs)},
                                [=, this, &scene]
                                {
                                    DrawSoftEffects(scene, getLight(),
                                                    GlowConstants{.depthScale = depthScale,
                                                                  .depthTexture = renderGraph.GetDescriptorIndex(sceneDepth),
                                                                  .noiseTexture = flameNoise->GetDescriptorIndex()});
                                });
            renderGraph.AddPass(
                {.name = "Fire and smoke over scene", .colorTarget = sceneColor, .inputs = {effects, sceneDepth}},
                [=, this]
                {
                    const D3D12_RECT rectangle{area->lowest.x, area->lowest.y, area->highest.x, area->highest.y};
                    commandList->RSSetScissorRects(1, &rectangle);
                    DrawPicture(PipelineKind::SoftEffects,
                                SoftEffectsConstants{.depthScale = depthScale,
                                                     .effectTexture = renderGraph.GetDescriptorIndex(effects),
                                                     .depthTexture = renderGraph.GetDescriptorIndex(sceneDepth)});
                });
        }

        // Smooths the scene with the results of the last frames. There are two textures: one holds the last result, the other
        // takes the new one, and in the next frame they change places.
        GraphTexture AddTemporalPass(GraphTexture sceneColor, GraphTexture motion, GraphTexture sceneDepth,
                                     Platform::WindowSize size)
        {
            constexpr std::array<std::string_view, 2> Names{"Even smooth scene", "Odd smooth scene"};
            const RenderTextureDescription description{.size = size, .format = HistoryFormat};
            const std::string_view lastName = Names[(frameNumber + 1) % Names.size()];

            RenderPassDescription pass{.name = "Temporal anti-aliasing", .inputs = {sceneColor, motion, sceneDepth}};
            const GraphTexture result = renderGraph.AddTexture(Names[frameNumber % Names.size()], description);
            pass.colorTarget = result;

            // Nothing is there in the first frame, after a change of the size and when the TAA was off.
            std::optional<GraphTexture> history;
            if (renderGraph.HasLastContent(lastName, description))
            {
                history = renderGraph.AddTexture(lastName, description);
                pass.inputs.push_back(*history);
            }

            renderGraph.AddPass(std::move(pass),
                                [=, this]
                                {
                                    TemporalAntiAliasingConstants constants{
                                        .sceneTexture = renderGraph.GetDescriptorIndex(sceneColor),
                                        .motionTexture = renderGraph.GetDescriptorIndex(motion),
                                        .depthTexture = renderGraph.GetDescriptorIndex(sceneDepth),
                                    };
                                    if (history.has_value())
                                        constants.historyTexture = renderGraph.GetDescriptorIndex(*history);
                                    DrawPicture(PipelineKind::TemporalAntiAliasing, constants);
                                });

            return result;
        }

        // Lets FSR or DLSS smooth the scene and stretch it over the picture. The tape comes afterwards: its edges are smooth
        // by themselves, and its words would be mixed with older pictures.
        GraphTexture AddUpscalerPasses(const Scene& scene, const glm::vec2& jitter, const CameraConstants& steadyCamera,
                                       GraphTexture sceneColor, GraphTexture motion, GraphTexture sceneDepth,
                                       Platform::WindowSize pictureSize)
        {
            const std::string name(AntiAliasingNames[static_cast<std::size_t>(antiAliasing)]);
            const GraphTexture result = renderGraph.AddTexture(
                "Upscaled scene", {.size = pictureSize, .format = SceneFormat, .isComputeOutput = true});
            const Camera camera = scene.camera;
            renderGraph.AddPass({.name = name, .computeOutput = result, .inputs = {sceneColor, motion, sceneDepth}},
                                [=, this]
                                {
                                    const UpscalerFrame frame{
                                        .color = renderGraph.GetResource(sceneColor),
                                        .depth = renderGraph.GetResource(sceneDepth),
                                        .motion = renderGraph.GetResource(motion),
                                        .output = renderGraph.GetResource(result),
                                        .sceneSize = sceneSize,
                                        .jitter = jitter,
                                        .millisecondsSinceLastFrame = ConvertToSeconds(timeSinceLastFrame) * 1000.0f,
                                        .nearDistance = camera.nearDistance,
                                        .farDistance = camera.farDistance,
                                        .verticalFieldOfView = camera.verticalFieldOfView,
                                        .isFirst = isFirstUpscaledFrame,
                                    };
                                    const std::expected<void, std::string> recorded =
                                        antiAliasing == AntiAliasing::DLSS ? dlssUpscaler->Record(commandList.Get(), frame)
                                                                           : fsrUpscaler->Record(commandList.Get(), frame);
                                    if (!recorded.has_value())
                                        StopUsingUpscaler(recorded.error());

                                    // Both have a descriptor heap of their own.
                                    descriptorHeap.Bind(commandList.Get());
                                });
            const TapeConstants tapeConstants{
                .depthScale = glm::vec2(static_cast<float>(sceneSize.width) / static_cast<float>(pictureSize.width),
                                        static_cast<float>(sceneSize.height) / static_cast<float>(pictureSize.height)),
                .depthJitter = jitter,
            };
            renderGraph.AddPass({.name = "Tape", .colorTarget = result, .inputs = {sceneDepth}},
                                [=, this, &scene]
                                {
                                    TapeConstants passConstants = tapeConstants;
                                    passConstants.depthTexture = renderGraph.GetDescriptorIndex(sceneDepth);
                                    DrawTape(PipelineKind::TapeOverScene, scene, steadyCamera, passConstants);
                                });

            return result;
        }

        // Draws everything that burns once more, alone and small, and spreads its light. So nothing else can glow: neither
        // flowers nor the sun on the water.
        GraphTexture AddBloomPasses(const Scene& scene, const CameraConstants& steadyCamera, float aspectRatio,
                                    GraphTexture sceneDepth)
        {
            // Always as many rows: the haze is equally wide on every screen, and the next step hides the pixels.
            constexpr int Height = 270;
            const RenderTextureDescription description{
                .size = {.width = static_cast<int>(std::lround(Height * aspectRatio)), .height = Height},
                .format = SceneFormat,
            };
            const GraphTexture light = renderGraph.AddTexture("Bloom light", description);
            const GraphTexture halfSpread = renderGraph.AddTexture("Half spread bloom", description);
            const GraphTexture bloom = renderGraph.AddTexture("Bloom", description);

            const glm::vec2 depthScale(static_cast<float>(sceneSize.width) / static_cast<float>(description.size.width),
                                       static_cast<float>(sceneSize.height) / static_cast<float>(description.size.height));
            renderGraph.AddPass(
                {.name = "Bloom light", .colorTarget = light, .inputs = {sceneDepth}},
                [=, this, &scene]
                {
                    const GlowConstants constants{.depthScale = depthScale,
                                                  .depthTexture = renderGraph.GetDescriptorIndex(sceneDepth),
                                                  .noiseTexture = flameNoise->GetDescriptorIndex()};
                    BindPipeline(PipelineKind::BloomFlame);
                    GraphicsPipeline::SetConstants(commandList.Get(), constants);
                    GraphicsPipeline::SetGround(commandList.Get(), frames[frameIndex].ground.GetAddress());
                    DrawRectangles(PipelineKind::BloomFlame, frames[frameIndex].flames, scene.flames.size(), steadyCamera);

                    BindPipeline(PipelineKind::BloomLight);
                    GraphicsPipeline::SetConstants(commandList.Get(), constants);
                    DrawRectangles(PipelineKind::BloomLight, frames[frameIndex].glows, scene.glows.size(), steadyCamera);
                });

            const auto addBlur =
                [&](std::string_view name, GraphTexture source, GraphTexture target, const glm::ivec2& direction)
            {
                renderGraph.AddPass({.name = std::string(name), .colorTarget = target, .inputs = {source}},
                                    [=, this]
                                    {
                                        DrawPicture(
                                            PipelineKind::BloomBlur,
                                            BloomBlurConstants{.direction = direction,
                                                               .lightTexture = renderGraph.GetDescriptorIndex(source)});
                                    });
            };
            addBlur("Bloom to the sides", light, halfSpread, glm::ivec2(1, 0));
            addBlur("Bloom up and down", halfSpread, bloom, glm::ivec2(0, 1));

            return bloom;
        }

        // Finds how much of the sky every pixel sees. The passes work in half the size of the scene: the result is soft
        // anyway.
        GraphTexture AddOcclusionPasses(const Scene& scene, float aspectRatio, GraphTexture sceneDepth,
                                        Platform::WindowSize fullSize)
        {
            const RenderTextureDescription description{.size = CalculateHalfSize(fullSize), .format = OcclusionFormat};
            const GraphTexture rawOcclusion = renderGraph.AddTexture("Raw occlusion", description);
            const GraphTexture occlusion = renderGraph.AddTexture("Occlusion", description);

            const AmbientOcclusionConstants constants{
                .radius = static_cast<float>(scene.lighting.occlusionRadius) / 100.0f,
                .reach = CalculateReach(scene.camera, aspectRatio),
                .depthFactors = CalculateDepthFactors(scene.camera),
            };
            renderGraph.AddPass({.name = "Ambient occlusion", .colorTarget = rawOcclusion, .inputs = {sceneDepth}},
                                [this, constants, sceneDepth]
                                {
                                    AmbientOcclusionConstants passConstants = constants;
                                    passConstants.depthTexture = renderGraph.GetDescriptorIndex(sceneDepth);
                                    DrawPicture(PipelineKind::AmbientOcclusion, passConstants);
                                });
            renderGraph.AddPass({.name = "Ambient occlusion blur", .colorTarget = occlusion, .inputs = {rawOcclusion}},
                                [this, rawOcclusion]
                                {
                                    DrawPicture(PipelineKind::AmbientOcclusionBlur,
                                                AmbientOcclusionBlurConstants{
                                                    .occlusionTexture = renderGraph.GetDescriptorIndex(rawOcclusion)});
                                });

            return occlusion;
        }

        std::expected<void, std::string> RecordCommands(const Scene& scene)
        {
            PROFILE_ZONE("Record commands");

            const Platform::WindowSize size = swapChain.GetSize();
            const float aspectRatio = static_cast<float>(size.width) / static_cast<float>(size.height);
            const glm::vec2 jitter = antiAliasing != AntiAliasing::Off
                                         ? CalculateJitter(frameNumber, CalculateJitterLength(sceneSize, size))
                                         : glm::vec2(0.0f);
            const CameraConstants steadyCamera{
                .viewProjection = CalculateViewProjection(scene.camera, aspectRatio),
                .position = scene.camera.position,
            };
            CameraConstants cameraConstants = steadyCamera;
            if (IsUpscalerUsed())
                cameraConstants.textureBias =
                    std::log2(static_cast<float>(sceneSize.width) / static_cast<float>(size.width)) + UpscalerTextureBias;
            else if (antiAliasing == AntiAliasing::TAA)
                cameraConstants.textureBias = TemporalTextureBias;
            cameraConstants.jitter = ConvertJitter(jitter, sceneSize);
            cameraConstants.viewProjection = MovePicture(steadyCamera.viewProjection, cameraConstants.jitter);

            const glm::vec3 directionToSun = CalculateDirectionToSun(scene.light.sun);
            const SunConstants sunConstants{
                .viewProjection = sunView.viewProjection,
                .directionToSun = directionToSun,
                .mapWidth = sunView.width,
                .texelSize = sunView.texelSize,
                .depthRange = sunView.depthRange,
                .color = scene.light.sun.color * scene.light.sun.brightness,
            };

            // Before the pipelines, because their shaders take textures from the heap.
            descriptorHeap.Bind(commandList.Get());

            if (trackMap.has_value())
                trackMap->Draw(commandList.Get(), pipelines[static_cast<std::size_t>(PipelineKind::TrackPrint)],
                               frames[frameIndex].trackPrints.GetAddress(), scene.newTrackPrints.size(),
                               scene.areTracksErased);

            renderGraph.StartFrame();
            const GraphTexture sceneColor = renderGraph.AddTexture(
                "Scene color", {.size = sceneSize, .format = SceneFormat, .clearColor = BackgroundColor});
            const GraphTexture sceneDepth =
                renderGraph.AddTexture("Scene depth", {.size = sceneSize, .format = RenderTexture::DepthFormat});
            const GraphTexture picture =
                renderGraph.AddBackBuffer(swapChain.GetBackBuffer(), swapChain.GetRenderTarget(), size);

            if (water.has_value())
                renderGraph.AddPass({.name = "Water surface"},
                                    [this]
                                    {
                                        const Frame& frame = frames[frameIndex];
                                        waterSurface->Calculate(commandList.Get(), frame.waterPushes.GetAddress(),
                                                                frame.ground.GetAddress());
                                    });

            const auto grassTileCount = grass.has_value() ? static_cast<std::uint32_t>(grass->GetSeenTiles().size()) : 0;
            if (grassTileCount > 0)
                renderGraph.AddPass({.name = "Grass"},
                                    [this, grassTileCount]
                                    {
                                        const Frame& frame = frames[frameIndex];
                                        grassPlants.Calculate(commandList.Get(), frame.grassTiles.GetAddress(), grassTileCount,
                                                              frame.ground.GetAddress());
                                    });

            RenderPassDescription scenePass{.name = "Scene", .colorTarget = sceneColor, .depthTarget = sceneDepth};
            std::optional<GraphTexture> shadowMap;
            std::optional<GraphTexture> shadowTiles;
            if (scene.lighting.areShadowsOn)
            {
                shadowMap = renderGraph.AddTexture("Shadow map", {.size = {.width = ShadowMapSize, .height = ShadowMapSize},
                                                                  .format = RenderTexture::SmallDepthFormat});
                scenePass.inputs.push_back(*shadowMap);
                renderGraph.AddPass(
                    {.name = "Shadows", .depthTarget = shadowMap},
                    [&] { DrawShapes(PipelineKind::Shadow, CameraConstants{.viewProjection = sunView.viewProjection}); });

                shadowTiles =
                    renderGraph.AddTexture("Shadow tiles", {.size = {.width = ShadowTileCount, .height = ShadowTileCount},
                                                            .format = ShadowTilesFormat});
                scenePass.inputs.push_back(*shadowTiles);
                renderGraph.AddPass(
                    {.name = "Shadow tiles", .colorTarget = shadowTiles, .inputs = {*shadowMap}},
                    [this, shadowMap]
                    {
                        GraphicsPipeline::SetInstances(commandList.Get(), frames[frameIndex].usedShadowTiles.GetAddress());
                        DrawPicture(PipelineKind::ShadowTiles,
                                    ShadowTilesConstants{.shadowMap = renderGraph.GetDescriptorIndex(*shadowMap)});
                    });
            }

            std::optional<GraphTexture> cloudMap;
            if (scene.light.clouds.shadowStrength > 0)
            {
                cloudMap = renderGraph.AddTexture(
                    "Cloud map", {.size = {.width = CloudMapSize, .height = CloudMapSize}, .format = CloudMapFormat});
                scenePass.inputs.push_back(*cloudMap);
                renderGraph.AddPass({.name = "Cloud map", .colorTarget = cloudMap}, [&] { DrawCloudMap(sunConstants); });
            }

            // The depth comes before the colors: the occlusion is found from it, and no light is calculated for what is hidden
            // in the end.
            // Without anti-aliasing nobody asks how far the pixels have moved, and the depth alone is drawn faster.
            std::optional<GraphTexture> motion;
            if (antiAliasing != AntiAliasing::Off)
            {
                motion = renderGraph.AddTexture("Motion", {.size = sceneSize, .format = MotionFormat});
                renderGraph.AddPass({.name = "Depth and motion", .colorTarget = motion, .depthTarget = sceneDepth},
                                    [&]
                                    {
                                        DrawShapes(PipelineKind::Motion, cameraConstants);
                                        DrawGroundShape(PipelineKind::GrassMotion, PipelineKind::GroundMotion,
                                                        cameraConstants);
                                        if (!IsUpscalerUsed())
                                            DrawTape(PipelineKind::TapeMotion, scene, steadyCamera);
                                    });
            }
            else
                renderGraph.AddPass({.name = "Depth", .depthTarget = sceneDepth},
                                    [&]
                                    {
                                        DrawShapes(PipelineKind::MeshDepth, cameraConstants);
                                        DrawGroundShape(PipelineKind::GrassDepth, PipelineKind::GroundDepth, cameraConstants);
                                    });

            std::optional<GraphTexture> occlusion;
            if (scene.lighting.isOcclusionOn)
            {
                occlusion = AddOcclusionPasses(scene, aspectRatio, sceneDepth, sceneSize);
                scenePass.inputs.push_back(*occlusion);
            }

            const auto getLight = [&]
            {
                SunConstants passConstants = sunConstants;
                if (shadowMap.has_value())
                {
                    passConstants.shadowMap = renderGraph.GetDescriptorIndex(*shadowMap);
                    passConstants.shadowTiles = renderGraph.GetDescriptorIndex(*shadowTiles);
                }
                if (cloudMap.has_value())
                    passConstants.cloudMap = renderGraph.GetDescriptorIndex(*cloudMap);
                const OcclusionConstants occlusionConstants{
                    .occlusionTexture =
                        occlusion.has_value() ? renderGraph.GetDescriptorIndex(*occlusion) : OcclusionConstants::NoOcclusion,
                    .strength = static_cast<float>(scene.lighting.occlusionStrength) / 100.0f,
                };
                return LightConstants{.camera = cameraConstants, .sun = passConstants, .occlusion = occlusionConstants};
            };
            RenderPassDescription lastScenePass = scenePass;
            lastScenePass.name = "Scene over smoke";
            renderGraph.AddPass(scenePass, [&] { DrawScene(scene, getLight()); });
            AddSoftEffectPasses(scene, cameraConstants.viewProjection, getLight, scenePass.inputs, sceneColor, sceneDepth,
                                size);
            renderGraph.AddPass(std::move(lastScenePass),
                                [&]
                                {
                                    DrawSceneOverSmoke(scene, getLight());
                                    if (!IsUpscalerUsed())
                                        DrawTape(PipelineKind::Tape, scene, steadyCamera);
                                });

            GraphTexture finishedScene = sceneColor;
            if (antiAliasing == AntiAliasing::TAA)
                finishedScene = AddTemporalPass(sceneColor, *motion, sceneDepth, size);
            else if (IsUpscalerUsed())
                finishedScene = AddUpscalerPasses(scene, jitter, steadyCamera, sceneColor, *motion, sceneDepth, size);

            RenderPassDescription tonePass{.name = "Tone mapping", .colorTarget = picture, .inputs = {finishedScene}};
            std::optional<GraphTexture> bloom;
            if (scene.postEffects.isBloomOn)
            {
                bloom = AddBloomPasses(scene, steadyCamera, aspectRatio, sceneDepth);
                tonePass.inputs.push_back(*bloom);
            }

            renderGraph.AddPass(
                std::move(tonePass),
                [&]
                {
                    DrawPicture(
                        PipelineKind::ToneMapping,
                        ToneMappingConstants{
                            .sceneTexture = renderGraph.GetDescriptorIndex(finishedScene),
                            .sharpness = static_cast<float>(GetUsedSharpness(scene.postEffects, antiAliasing)) / 100.0f,
                            .vignette = scene.postEffects.isVignetteOn ? VignetteStrength : 0.0f,
                            .bloomTexture =
                                bloom.has_value() ? renderGraph.GetDescriptorIndex(*bloom) : ToneMappingConstants::NoBloom,
                            .shock = scene.postEffects.isVignetteOn ? scene.shock : 0.0f,
                            .aberration = scene.postEffects.isChromaticAberrationOn ? scene.shock * AberrationStrength : 0.0f,
                        });
                });

            // The marks and the interface go over the finished picture and need no depth.
            if (!isFrameHidden)
                renderGraph.AddPass({.name = "Interface", .colorTarget = picture},
                                    [&]
                                    {
                                        DrawRectangles(PipelineKind::Mark, frames[frameIndex].marks, scene.marks.size(),
                                                       steadyCamera);
                                        debugInterface->Draw(commandList.Get());
                                    });

            return renderGraph.Execute(device, descriptorHeap, commandList.Get(), timer, frameIndex);
        }

        std::expected<void, std::string> SetPictureSize(Platform::WindowSize pictureSize)
        {
            // A picture without pixels cannot exist. Then the old size stays: there is nothing to see anyway.
            const bool isEmpty = pictureSize.width <= 0 || pictureSize.height <= 0;
            if (isEmpty || pictureSize == swapChain.GetSize())
                return {};

            if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                return waited;

            return swapChain.Resize(device.GetDevice(), pictureSize);
        }

        std::expected<void, std::string> DrawFrame(const Scene& scene, bool isVSyncOn)
        {
            PROFILE_ZONE("Draw frame");

            Frame& frame = frames[frameIndex];

            // The commands recorded here two frames ago must be done before their memory is used again.
            const TimePoint waitStart = Clock::now();
            {
                PROFILE_ZONE("Wait for the video card");
                if (const auto waited = commandQueue.WaitFor(frame.fenceValue); !waited.has_value())
                    return waited;
            }

            statistics.waitingTime = Clock::now() - waitStart;
            GPUTimes times = timer.Read(frameIndex);
            statistics.videoCardTime = times.frame;
            passTimes = std::move(times.passes);

            const TimePoint frameStart = Clock::now();
            timeSinceLastFrame = frameStart - lastFrameStart;
            lastFrameStart = frameStart;

            if (const auto prepared = PrepareAntiAliasing(scene); !prepared.has_value())
                return prepared;

            const Platform::WindowSize size = swapChain.GetSize();
            const float aspectRatio = static_cast<float>(size.width) / static_cast<float>(size.height);
            const glm::mat4 viewProjection = CalculateViewProjection(scene.camera, aspectRatio);
            const glm::vec3 directionToSun = CalculateDirectionToSun(scene.light.sun);
            sunView = CalculateSunView(scene.camera, aspectRatio, directionToSun, ShadowMapSize);
            const DrawListViews views{
                .camera = viewProjection,
                .sun = scene.lighting.areShadowsOn ? std::optional(sunView.viewProjection) : std::nullopt,
                .directionToSun = directionToSun,
            };
            // The draw list replaces the camera of the last frame by the new one.
            const glm::mat4 previousViewProjection = drawList.previousCamera.value_or(viewProjection);
            BuildDrawList(scene, modelParts, views, drawList);

            if (const auto written = frame.instances.Write(device, std::as_bytes(std::span(drawList.instances)));
                !written.has_value())
                return written;
            const std::vector<std::uint32_t> usedShadowTiles =
                FindUsedShadowTiles(drawList.shadowSpheres, sunView, ShadowTileCount);
            if (const auto written = frame.usedShadowTiles.Write(device, std::as_bytes(std::span(usedShadowTiles)));
                !written.has_value())
                return written;
            if (const auto written = frame.marks.Write(device, std::as_bytes(std::span(scene.marks))); !written.has_value())
                return written;
            if (const auto written = frame.surfaceMarks.Write(device, std::as_bytes(std::span(scene.surfaceMarks)));
                !written.has_value())
                return written;
            if (const auto written = frame.debris.Write(device, std::as_bytes(std::span(scene.debris))); !written.has_value())
                return written;
            if (const auto written = frame.puffs.Write(device, std::as_bytes(std::span(scene.puffs))); !written.has_value())
                return written;
            if (const auto written = frame.flames.Write(device, std::as_bytes(std::span(scene.flames))); !written.has_value())
                return written;
            sortedGlows = scene.glows;
            const auto others =
                std::ranges::stable_partition(sortedGlows, [](const Glow& glow) { return glow.kind == Glow::Kind::Fire; });
            fireBallCount = sortedGlows.size() - others.size();
            if (const auto written = frame.glows.Write(device, std::as_bytes(std::span(sortedGlows))); !written.has_value())
                return written;
            if (const auto written = frame.beacons.Write(device, std::as_bytes(std::span(scene.beacons)));
                !written.has_value())
                return written;
            if (const auto written = frame.tape.Write(device, std::as_bytes(std::span(scene.tape))); !written.has_value())
                return written;

            const SkyLight& sky = scene.light.sky;
            const bool areFramesMixed = antiAliasing != AntiAliasing::Off;
            SkyConstants skyConstants{
                .zenithColor = sky.zenithColor * sky.brightness,
                .horizonColor = sky.horizonColor * sky.brightness,
                .groundColor = sky.groundColor * sky.brightness,
                .cloudOffset = CalculateCloudOffset(scene.time),
                .cloudShadowStrength = static_cast<float>(scene.light.clouds.shadowStrength) / 100.0f,
                .sampleTurn = areFramesMixed ? CalculateSampleTurn(frameNumber) : 0.0f,
                .areFramesMixed = areFramesMixed ? 1u : 0u,
                .shadowSoftness = std::tan(SunSpread) * static_cast<float>(scene.lighting.shadowSoftness) / 100.0f,
                .lampCount = static_cast<std::uint32_t>(std::min(scene.lamps.size(), MaxLampCount)),
            };
            for (std::size_t index = 0; index < skyConstants.lampCount; ++index)
                skyConstants.lamps[index] = {.position = scene.lamps[index].position, .color = scene.lamps[index].color};
            std::ranges::copy(scene.hitMarks | std::views::take(MaxHitMarkCount), skyConstants.hitMarks.begin());
            if (const auto written = frame.sky.Write(device, std::as_bytes(std::span(&skyConstants, 1))); !written.has_value())
                return written;

            // The shaders of the meshes read them, too, because of the wind.
            GroundConstants groundConstants;
            if (ground.has_value())
            {
                const WindState wind = CalculateWind(scene.time);
                groundConstants =
                    ground->GetConstants(previousViewProjection, wind, lastWind.value_or(wind), trackMap->GetDescriptorIndex(),
                                         scene.isGrassVolumetric, water.has_value() ? water->GetNoiseTexture() : 0);
                WriteShockWaves(scene.blasts, wind.time, groundConstants);
                if (water.has_value())
                {
                    if (scene.isWaterErased)
                        waterSurface->Erase();
                    waterSurface->Prepare(glm::vec2(scene.camera.target.x, scene.camera.target.z), scene.newWaterTickCount,
                                          scene.newWaterPushes);
                    groundConstants.waterSurfaceTexture = waterSurface->GetDescriptorIndex();
                    groundConstants.interpolationFactor = scene.interpolationFactor;
                    groundConstants.firstWaterCell = waterSurface->GetFirstCell();
                }
                lastWind = wind;
            }
            if (const auto written = frame.ground.Write(device, std::as_bytes(std::span(&groundConstants, 1)));
                !written.has_value())
                return written;

            if (ground.has_value())
            {
                if (const auto written = frame.trackPrints.Write(device, std::as_bytes(std::span(scene.newTrackPrints)));
                    !written.has_value())
                    return written;

                if (const auto written = frame.waterPushes.Write(device, std::as_bytes(std::span(scene.newWaterPushes)));
                    !written.has_value())
                    return written;

                ground->SelectPieces(viewProjection);
                if (scene.isGrassVolumetric)
                    grass->SelectTiles(viewProjection);
                else
                    grass->SelectNone();
                if (const auto written = frame.grassTiles.Write(device, std::as_bytes(std::span(grass->GetSeenTiles())));
                    !written.has_value())
                    return written;

                if (const auto tileCount = static_cast<std::uint32_t>(grass->GetSeenTiles().size());
                    !grassPlants.HasRoomFor(tileCount))
                {
                    // The frame in work still reads the old buffer.
                    if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                        return waited;
                    if (const auto grown = grassPlants.Grow(device, tileCount); !grown.has_value())
                        return grown;
                }
            }

            if (const auto reset = CheckResult("Reset of the command allocator", frame.commandAllocator->Reset());
                !reset.has_value())
                return reset;

            if (const auto reset =
                    CheckResult("Reset of the command list", commandList->Reset(frame.commandAllocator.Get(), nullptr));
                !reset.has_value())
                return reset;

            timer.Start(commandList.Get(), frameIndex);
            if (const auto recorded = RecordCommands(scene); !recorded.has_value())
                return recorded;
            timer.Stop(commandList.Get(), frameIndex);

            std::optional<std::expected<PictureCapture, std::string>> capture;
            if (isFrameHidden || !picturePath.empty())
                capture = PictureCapture::Record(device, commandList.Get(), swapChain.GetBackBuffer());

            if (const auto closed = CheckResult("Close of the command list", commandList->Close()); !closed.has_value())
                return closed;

            commandQueue.Execute(commandList.Get());

            // A hidden frame stays in the back buffer, and the next one is drawn over it.
            const TimePoint presentStart = Clock::now();
            if (!isFrameHidden)
            {
                PROFILE_ZONE("Present");
                if (const auto presented = swapChain.Present(isVSyncOn); !presented.has_value())
                    return presented;
            }

            statistics.waitingTime += Clock::now() - presentStart;

            const std::expected<std::uint64_t, std::string> fenceValue = commandQueue.Signal();
            if (!fenceValue.has_value())
                return std::unexpected(fenceValue.error());

            frame.fenceValue = *fenceValue;
            frameIndex = (frameIndex + 1) % FramesInFlight;

            // The allocator asks Windows about the memory again only when it sees a new frame.
            device.GetAllocator()->SetCurrentFrameIndex(++frameNumber);

            if (!capture.has_value())
                return {};

            if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                return waited;

            if (isFrameHidden)
            {
                if (!capture->has_value())
                    return std::unexpected(capture->error());

                std::expected<ImageData, std::string> image = (*capture)->Read();
                if (!image.has_value())
                    return std::unexpected(image.error());

                hiddenPicture = std::move(*image);
                return {};
            }

            const std::filesystem::path path = std::exchange(picturePath, {});
            const std::expected<void, std::string> saved =
                capture->has_value() ? SavePicture(**capture, path) : std::unexpected(capture->error());
            if (!saved.has_value())
                Log::Write(LogCategory::Renderer, LogLevel::Error, "The picture was not saved: {}", saved.error());

            return {};
        }

        std::expected<ImageData, std::string> TakePicture(const Scene& scene, Platform::WindowSize pictureSize)
        {
            if (const auto set = SetPictureSize(pictureSize); !set.has_value())
                return std::unexpected(set.error());

            isFrameHidden = true;
            const std::expected<void, std::string> drawn = DrawFrame(scene, false);
            isFrameHidden = false;
            if (!drawn.has_value())
                return std::unexpected(drawn.error());

            return std::exchange(hiddenPicture, {});
        }

        std::expected<void, std::string> AddFlameNoise()
        {
            std::expected<ResourceUploader, std::string> uploader = ResourceUploader::Create(device);
            if (!uploader.has_value())
                return std::unexpected(uploader.error());

            std::expected<Texture, std::string> texture = Texture::Create(
                device.GetDevice(), *uploader, descriptorHeap, CreateFlameNoise(), ColorSpace::Linear, "Noise of the flames");
            if (!texture.has_value())
                return std::unexpected(texture.error());

            if (const auto uploaded = uploader->Finish(commandQueue); !uploaded.has_value())
                return std::unexpected(uploaded.error());

            flameNoise = std::move(*texture);

            return {};
        }

        std::expected<std::uint64_t, std::string> AddInterfacePicture(ImageData image, std::string_view name)
        {
            std::expected<ResourceUploader, std::string> uploader = ResourceUploader::Create(device);
            if (!uploader.has_value())
                return std::unexpected(uploader.error());

            // The interface writes colors into the picture as they are stored, so they must not be converted.
            std::expected<Texture, std::string> texture =
                Texture::Create(device.GetDevice(), *uploader, descriptorHeap,
                                CreateTextureData(std::move(image), ColorSpace::Linear), ColorSpace::Linear, name);
            if (!texture.has_value())
                return std::unexpected(texture.error());

            if (const auto uploaded = uploader->Finish(commandQueue); !uploaded.has_value())
                return std::unexpected(uploaded.error());

            interfacePictures.push_back(std::move(*texture));

            return descriptorHeap.GetGPUHandle(interfacePictures.back().GetDescriptorIndex()).ptr;
        }

        static std::expected<void, std::string> SavePicture(const PictureCapture& capture, const std::filesystem::path& path)
        {
            const std::expected<ImageData, std::string> image = capture.Read();
            if (!image.has_value())
                return std::unexpected(image.error());

            const std::expected<std::vector<std::byte>, std::string> file = EncodeImage(*image);
            if (!file.has_value())
                return std::unexpected(file.error());

            return WriteBinaryFile(path, *file);
        }

        // When the video card is lost, every call fails, and the error of the call says nothing. The device knows why.
        std::string ExplainFailure(const std::string& failure) const
        {
            const HRESULT reason = device.GetDevice()->GetDeviceRemovedReason();
            if (SUCCEEDED(reason))
                return failure;

            return std::format("The connection to the video card is lost: {}. Please start the game again. "
                               "If this happens often, installing the newest driver may help.\n\n{}, reason 0x{:08X}",
                               DescribeDeviceRemoval(reason), failure, static_cast<std::uint32_t>(reason));
        }
    };

    std::expected<RenderSystem, std::string> RenderSystem::Create(const Platform::Window& window)
    {
        std::expected<Device, std::string> device = Device::Create();
        if (!device.has_value())
            return std::unexpected(device.error());

        std::expected<CommandQueue, std::string> commandQueue = CommandQueue::Create(device->GetDevice());
        if (!commandQueue.has_value())
            return std::unexpected(commandQueue.error());

        std::expected<SwapChain, std::string> swapChain =
            SwapChain::Create(device->GetFactory(), device->GetDevice(), commandQueue->GetQueue(),
                              static_cast<HWND>(window.GetNativeHandle()), window.GetSizeInPixels());
        if (!swapChain.has_value())
            return std::unexpected(swapChain.error());

        std::expected<DescriptorHeap, std::string> descriptorHeap = DescriptorHeap::Create(device->GetDevice());
        if (!descriptorHeap.has_value())
            return std::unexpected(descriptorHeap.error());

        std::expected<std::vector<GraphicsPipeline>, std::string> pipelines = CreatePipelines(device->GetDevice());
        if (!pipelines.has_value())
            return std::unexpected(pipelines.error());

        std::expected<GrassPlants, std::string> grassPlants = GrassPlants::Create(device->GetDevice());
        if (!grassPlants.has_value())
            return std::unexpected(grassPlants.error());

        std::expected<GPUTimer, std::string> timer = GPUTimer::Create(*device, commandQueue->GetQueue(), FramesInFlight);
        if (!timer.has_value())
            return std::unexpected(timer.error());

        auto state = std::make_unique<State>(std::move(*device), std::move(*commandQueue), std::move(*swapChain),
                                             std::move(*descriptorHeap), std::move(*pipelines), std::move(*grassPlants),
                                             std::move(*timer));
        if (const auto created = state->CreateCommandLists(); !created.has_value())
            return std::unexpected(created.error());

        std::expected<WaterSurface, std::string> waterSurface = WaterSurface::Create(state->device, state->descriptorHeap);
        if (!waterSurface.has_value())
            return std::unexpected(waterSurface.error());

        state->waterSurface = std::move(*waterSurface);
        if (const auto added = state->AddFlameNoise(); !added.has_value())
            return std::unexpected(added.error());

        std::expected<std::unique_ptr<DebugInterfaceRenderer>, std::string> debugInterface =
            DebugInterfaceRenderer::Create(state->device.GetDevice(), state->commandQueue.GetQueue(), state->descriptorHeap,
                                           static_cast<int>(FramesInFlight), SwapChain::Format);
        if (!debugInterface.has_value())
            return std::unexpected(debugInterface.error());

        state->debugInterface = std::move(*debugInterface);
        state->CheckAntiAliasingSupport();

        return RenderSystem(std::move(state));
    }

    RenderSystem::RenderSystem(std::unique_ptr<State> state) noexcept
        : m_state(std::move(state))
    {}

    RenderSystem::RenderSystem(RenderSystem&& other) noexcept = default;
    RenderSystem& RenderSystem::operator=(RenderSystem&& other) noexcept = default;

    RenderSystem::~RenderSystem() = default;

    void RenderSystem::WaitForNextFrame() const
    {
        PROFILE_ZONE("Wait for the next frame");

        m_state->swapChain.WaitUntilReady();
    }

    std::expected<ModelHandle, std::string> RenderSystem::AddModel(ModelData data, std::string_view name)
    {
        std::expected<ModelHandle, std::string> model = m_state->AddModel(std::move(data), name);
        if (!model.has_value())
            return std::unexpected(m_state->ExplainFailure(model.error()));

        return model;
    }

    std::expected<void, std::string> RenderSystem::RemoveModels()
    {
        const std::expected<void, std::string> removed = m_state->RemoveModels();
        if (!removed.has_value())
            return std::unexpected(m_state->ExplainFailure(removed.error()));

        return {};
    }

    std::expected<void, std::string> RenderSystem::SetGround(const GroundData& data)
    {
        const std::expected<void, std::string> set = m_state->SetGround(data);
        if (!set.has_value())
            return std::unexpected(m_state->ExplainFailure(set.error()));

        return {};
    }

    std::expected<void, std::string> RenderSystem::UpdateGroundMap(const ImageData& part, glm::ivec2 firstPixel,
                                                                   const ImageData& whole)
    {
        return m_state->UpdateGroundMap(part, firstPixel, whole);
    }

    std::expected<void, std::string> RenderSystem::SetGroundLayout(const GroundLayout& layout)
    {
        const std::expected<void, std::string> set = m_state->SetGroundLayout(layout);
        if (!set.has_value())
            return std::unexpected(m_state->ExplainFailure(set.error()));

        return {};
    }

    std::expected<void, std::string> RenderSystem::DrawFrame(const Scene& scene, Platform::WindowSize pictureSize,
                                                             bool isVSyncOn)
    {
        std::expected<void, std::string> drawn = m_state->SetPictureSize(pictureSize);
        if (drawn.has_value())
            drawn = m_state->DrawFrame(scene, isVSyncOn);

        if (!drawn.has_value())
            return std::unexpected(m_state->ExplainFailure(drawn.error()));

        return {};
    }

    const AntiAliasingSupport& RenderSystem::GetAntiAliasingSupport() const noexcept
    {
        return m_state->support;
    }

    FrameStatistics RenderSystem::GetStatistics() const
    {
        // "Local" is the memory on the video card. A card built into the processor has none: there, all memory counts as
        // local.
        D3D12MA::Budget localBudget{};
        m_state->device.GetAllocator()->GetBudget(&localBudget, nullptr);

        FrameStatistics statistics = m_state->statistics;
        statistics.usedVideoMemory = localBudget.UsageBytes;
        statistics.availableVideoMemory = localBudget.BudgetBytes;

        return statistics;
    }

    const std::vector<PassTime>& RenderSystem::GetPassTimes() const noexcept
    {
        return m_state->passTimes;
    }

    std::expected<ImageData, std::string> RenderSystem::TakePicture(const Scene& scene, Platform::WindowSize pictureSize)
    {
        std::expected<ImageData, std::string> picture = m_state->TakePicture(scene, pictureSize);
        if (!picture.has_value())
            return std::unexpected(m_state->ExplainFailure(picture.error()));

        return picture;
    }

    std::expected<std::uint64_t, std::string> RenderSystem::AddInterfacePicture(ImageData image, std::string_view name)
    {
        const std::expected<std::uint64_t, std::string> added = m_state->AddInterfacePicture(std::move(image), name);
        if (!added.has_value())
            return std::unexpected(m_state->ExplainFailure(added.error()));

        return added;
    }

    void RenderSystem::SavePictureOfNextFrame(std::filesystem::path path)
    {
        m_state->picturePath = std::move(path);
    }

    const std::string& RenderSystem::GetVideoCardDescription() const noexcept
    {
        return m_state->device.GetDescription();
    }
}
