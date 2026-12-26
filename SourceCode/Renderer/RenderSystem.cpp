#include "Renderer/RenderSystem.h"

#include "Core/Logging/Log.h"
#include "Renderer/Camera.h"
#include "Renderer/CommandQueue.h"
#include "Renderer/DebugInterfaceRenderer.h"
#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/DirectXError.h"
#include "Renderer/DrawList.h"
#include "Renderer/GPUTimer.h"
#include "Renderer/GraphicsPipeline.h"
#include "Renderer/Mesh.h"
#include "Renderer/Model.h"
#include "Renderer/RenderGraph.h"
#include "Renderer/RenderTexture.h"
#include "Renderer/ResourceUploader.h"
#include "Renderer/SunView.h"
#include "Renderer/SwapChain.h"
#include "Renderer/UploadBuffer.h"

#include <glm/trigonometric.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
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

        // Pixels at a side of the shadow map. In the usual picture one of them is about 3 cm of the ground.
        constexpr int ShadowMapSize = 2048;

        // How far the light of the sun spreads, at a softness of 100 %. The real sun has a quarter of a degree, but then the
        // edges would hardly look soft from the height of the camera.
        constexpr float SunSpread = glm::radians(1.5f);

        // What a frame needs for itself, because the previous one may still be in work.
        struct Frame
        {
            // The memory of the recorded commands. It may be cleared only when the card has run them.
            ComPtr<ID3D12CommandAllocator> commandAllocator;

            // Where the things of the frame are.
            UploadBuffer instances;
            UploadBuffer marks;
            UploadBuffer tape;
            UploadBuffer sky;

            // The card is done with the frame when the fence reaches this value.
            std::uint64_t fenceValue = 0;
        };
    }

    struct RenderSystem::State
    {
        Device device;
        CommandQueue commandQueue;
        SwapChain swapChain;
        DescriptorHeap descriptorHeap;
        GraphicsPipeline shadowPipeline;
        GraphicsPipeline meshPipeline;
        GraphicsPipeline markPipeline;
        GraphicsPipeline tapePipeline;
        GraphicsPipeline toneMappingPipeline;
        GPUTimer timer;

        RenderGraph renderGraph{FramesInFlight}; // After the descriptor heap, whose address it keeps

        std::array<Frame, FramesInFlight> frames;
        std::size_t frameIndex = 0;
        ComPtr<ID3D12GraphicsCommandList> commandList;
        std::uint32_t frameNumber = 0;
        FrameStatistics statistics;

        // Created last, because they keep the address of the descriptor heap.
        std::unique_ptr<DebugInterfaceRenderer> debugInterface;
        std::vector<Model> models; // ModelHandle is an index in this list and in the next one
        std::vector<std::vector<ModelNode>> nodesOfModels;
        DrawList drawList; // Kept between frames, so that its memory is used again

        State(Device newDevice, CommandQueue newCommandQueue, SwapChain newSwapChain, DescriptorHeap newDescriptorHeap,
              GraphicsPipeline newShadowPipeline, GraphicsPipeline newMeshPipeline, GraphicsPipeline newMarkPipeline,
              GraphicsPipeline newTapePipeline, GraphicsPipeline newToneMappingPipeline, GPUTimer newTimer)
            : device(std::move(newDevice))
            , commandQueue(std::move(newCommandQueue))
            , swapChain(std::move(newSwapChain))
            , descriptorHeap(std::move(newDescriptorHeap))
            , shadowPipeline(std::move(newShadowPipeline))
            , meshPipeline(std::move(newMeshPipeline))
            , markPipeline(std::move(newMarkPipeline))
            , tapePipeline(std::move(newTapePipeline))
            , toneMappingPipeline(std::move(newToneMappingPipeline))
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

            std::vector<ModelNode> nodes = std::move(data.nodes);
            std::expected<Model, std::string> model =
                Model::Create(device.GetDevice(), *uploader, descriptorHeap, std::move(data), name);
            if (!model.has_value())
                return std::unexpected(model.error());

            if (const auto uploaded = uploader->Finish(commandQueue); !uploaded.has_value())
                return std::unexpected(uploaded.error());

            models.push_back(std::move(*model));
            nodesOfModels.push_back(std::move(nodes));

            return ModelHandle{.index = static_cast<std::uint32_t>(models.size() - 1)};
        }

        // For figures whose shader makes two triangles out of every element of the buffer.
        void DrawRectangles(const GraphicsPipeline& pipeline, const UploadBuffer& buffer, std::size_t count,
                            const CameraConstants& cameraConstants) const
        {
            if (count == 0)
                return;

            constexpr UINT VertexCount = 6;
            pipeline.Bind(commandList.Get());
            GraphicsPipeline::SetConstants(commandList.Get(), cameraConstants);
            GraphicsPipeline::SetInstances(commandList.Get(), buffer.GetAddress());
            commandList->DrawInstanced(VertexCount, static_cast<UINT>(count), 0, 0);
        }

        // The depth of everything that throws a shadow, as the sun sees it.
        void DrawShadowMap(const SunView& sunView) const
        {
            shadowPipeline.Bind(commandList.Get());
            GraphicsPipeline::SetConstants(commandList.Get(), CameraConstants{.viewProjection = sunView.viewProjection});
            GraphicsPipeline::SetInstances(commandList.Get(), frames[frameIndex].instances.GetAddress());
            for (DrawBatch batch : drawList.batches)
            {
                batch.instanceCount = batch.shadowInstanceCount;
                if (batch.instanceCount > 0)
                    models[batch.model].Draw(commandList.Get(), batch);
            }
        }

        // Everything that has a place in the world, in linear numbers.
        void DrawScene(const Scene& scene, const CameraConstants& cameraConstants, const SunConstants& sunConstants) const
        {
            meshPipeline.Bind(commandList.Get());
            GraphicsPipeline::SetConstants(commandList.Get(), cameraConstants);
            GraphicsPipeline::SetConstants(commandList.Get(), sunConstants);
            GraphicsPipeline::SetSky(commandList.Get(), frames[frameIndex].sky.GetAddress());
            GraphicsPipeline::SetInstances(commandList.Get(), frames[frameIndex].instances.GetAddress());
            for (const DrawBatch& batch : drawList.batches)
                models[batch.model].Draw(commandList.Get(), batch);
            DrawRectangles(tapePipeline, frames[frameIndex].tape, scene.tape.size(), cameraConstants);
        }

        void MapTones(UINT sceneTexture, ToneCurve curve) const
        {
            constexpr UINT VertexCount = 3;
            toneMappingPipeline.Bind(commandList.Get());
            const ToneMappingConstants constants{.sceneTexture = sceneTexture, .curve = static_cast<std::uint32_t>(curve)};
            GraphicsPipeline::SetConstants(commandList.Get(), constants);
            commandList->DrawInstanced(VertexCount, 1, 0, 0);
        }

        std::expected<void, std::string> RecordCommands(const Scene& scene)
        {
            const Platform::WindowSize size = swapChain.GetSize();
            const float aspectRatio = static_cast<float>(size.width) / static_cast<float>(size.height);
            const CameraConstants cameraConstants{
                .viewProjection = CalculateViewProjection(scene.camera, aspectRatio),
                .position = scene.camera.position,
            };

            const glm::vec3 directionToSun = CalculateDirectionToSun(scene.light.sun);
            const SunView sunView = CalculateSunView(scene.camera, aspectRatio, directionToSun, ShadowMapSize);

            // Before the pipelines, because their shaders take textures from the heap.
            descriptorHeap.Bind(commandList.Get());

            renderGraph.StartFrame();
            const GraphTexture sceneColor =
                renderGraph.AddTexture("Scene color", {.size = size, .format = SceneFormat, .clearColor = BackgroundColor});
            const GraphTexture sceneDepth = renderGraph.AddTexture(
                "Scene depth", {.size = size, .format = RenderTexture::DepthFormat, .isShaderInput = false});
            const GraphTexture picture =
                renderGraph.AddBackBuffer(swapChain.GetBackBuffer(), swapChain.GetRenderTarget(), size);

            RenderPassDescription scenePass{.name = "Scene", .colorTarget = sceneColor, .depthTarget = sceneDepth};
            std::optional<GraphTexture> shadowMap;
            if (scene.lighting.areShadowsOn)
            {
                shadowMap = renderGraph.AddTexture("Shadow map", {.size = {.width = ShadowMapSize, .height = ShadowMapSize},
                                                                  .format = RenderTexture::SmallDepthFormat});
                scenePass.inputs.push_back(*shadowMap);
                renderGraph.AddPass({.name = "Shadows", .depthTarget = shadowMap}, [&] { DrawShadowMap(sunView); });
            }

            renderGraph.AddPass(std::move(scenePass),
                                [&]
                                {
                                    const SunConstants sunConstants{
                                        .viewProjection = sunView.viewProjection,
                                        .directionToSun = directionToSun,
                                        .shadowMap = shadowMap.has_value() ? renderGraph.GetDescriptorIndex(*shadowMap)
                                                                           : SunConstants::NoShadowMap,
                                        .mapWidth = sunView.width,
                                        .texelSize = sunView.texelSize,
                                        .depthRange = sunView.depthRange,
                                        .softness =
                                            std::tan(SunSpread) * static_cast<float>(scene.lighting.shadowSoftness) / 100.0f,
                                        .color = scene.light.sun.color * scene.light.sun.brightness,
                                    };
                                    DrawScene(scene, cameraConstants, sunConstants);
                                });

            renderGraph.AddPass({.name = "Tone mapping", .colorTarget = picture, .inputs = {sceneColor}},
                                [&] { MapTones(renderGraph.GetDescriptorIndex(sceneColor), scene.postEffects.toneCurve); });

            // The marks and the interface go over the finished picture and need no depth.
            renderGraph.AddPass({.name = "Interface", .colorTarget = picture},
                                [&]
                                {
                                    DrawRectangles(markPipeline, frames[frameIndex].marks, scene.marks.size(),
                                                   cameraConstants);
                                    debugInterface->Draw(commandList.Get());
                                });

            return renderGraph.Execute(device, descriptorHeap, commandList.Get());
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
            Frame& frame = frames[frameIndex];

            // The commands recorded here two frames ago must be done before their memory is used again.
            const TimePoint waitStart = Clock::now();
            if (const auto waited = commandQueue.WaitFor(frame.fenceValue); !waited.has_value())
                return waited;

            statistics.waitingTime = Clock::now() - waitStart;
            statistics.videoCardTime = timer.Read(frameIndex);

            BuildDrawList(scene, nodesOfModels, drawList);
            if (const auto written = frame.instances.Write(device, std::as_bytes(std::span(drawList.instances)));
                !written.has_value())
                return written;
            if (const auto written = frame.marks.Write(device, std::as_bytes(std::span(scene.marks))); !written.has_value())
                return written;
            if (const auto written = frame.tape.Write(device, std::as_bytes(std::span(scene.tape))); !written.has_value())
                return written;

            const SkyLight& sky = scene.light.sky;
            const SkyConstants skyConstants{
                .zenithColor = sky.zenithColor * sky.brightness,
                .horizonColor = sky.horizonColor * sky.brightness,
                .groundColor = sky.groundColor * sky.brightness,
            };
            if (const auto written = frame.sky.Write(device, std::as_bytes(std::span(&skyConstants, 1))); !written.has_value())
                return written;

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

            if (const auto closed = CheckResult("Close of the command list", commandList->Close()); !closed.has_value())
                return closed;

            commandQueue.Execute(commandList.Get());

            const TimePoint presentStart = Clock::now();
            if (const auto presented = swapChain.Present(isVSyncOn); !presented.has_value())
                return presented;

            statistics.waitingTime += Clock::now() - presentStart;

            const std::expected<std::uint64_t, std::string> fenceValue = commandQueue.Signal();
            if (!fenceValue.has_value())
                return std::unexpected(fenceValue.error());

            frame.fenceValue = *fenceValue;
            frameIndex = (frameIndex + 1) % FramesInFlight;

            // The allocator asks Windows about the memory again only when it sees a new frame.
            device.GetAllocator()->SetCurrentFrameIndex(++frameNumber);

            return {};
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

        const GraphicsPipelineDescription shadowPipelineDescription{
            .shaderName = "Shadow",
            .inputLayout = Mesh::GetInputLayout(),
            .depthFormat = RenderTexture::SmallDepthFormat,
        };
        std::expected<GraphicsPipeline, std::string> shadowPipeline =
            GraphicsPipeline::Create(device->GetDevice(), shadowPipelineDescription);
        if (!shadowPipeline.has_value())
            return std::unexpected(shadowPipeline.error());

        const GraphicsPipelineDescription meshPipelineDescription{
            .shaderName = "Mesh",
            .inputLayout = Mesh::GetInputLayout(),
            .renderTargetFormat = SceneFormat,
            .depthFormat = RenderTexture::DepthFormat,
        };
        std::expected<GraphicsPipeline, std::string> meshPipeline =
            GraphicsPipeline::Create(device->GetDevice(), meshPipelineDescription);
        if (!meshPipeline.has_value())
            return std::unexpected(meshPipeline.error());

        const GraphicsPipelineDescription markPipelineDescription{
            .shaderName = "Mark",
            .inputLayout = {},
            .isTransparent = true,
            .renderTargetFormat = SwapChain::Format,
        };
        std::expected<GraphicsPipeline, std::string> markPipeline =
            GraphicsPipeline::Create(device->GetDevice(), markPipelineDescription);
        if (!markPipeline.has_value())
            return std::unexpected(markPipeline.error());

        // A part of the scene, so it has the targets of the meshes.
        const GraphicsPipelineDescription tapePipelineDescription{
            .shaderName = "Tape",
            .inputLayout = {},
            .isTransparent = true,
            .renderTargetFormat = SceneFormat,
            .depthFormat = RenderTexture::DepthFormat,
        };
        std::expected<GraphicsPipeline, std::string> tapePipeline =
            GraphicsPipeline::Create(device->GetDevice(), tapePipelineDescription);
        if (!tapePipeline.has_value())
            return std::unexpected(tapePipeline.error());

        const GraphicsPipelineDescription toneMappingPipelineDescription{
            .shaderName = "ToneMapping",
            .inputLayout = {},
            .renderTargetFormat = SwapChain::Format,
        };
        std::expected<GraphicsPipeline, std::string> toneMappingPipeline =
            GraphicsPipeline::Create(device->GetDevice(), toneMappingPipelineDescription);
        if (!toneMappingPipeline.has_value())
            return std::unexpected(toneMappingPipeline.error());

        std::expected<GPUTimer, std::string> timer = GPUTimer::Create(*device, commandQueue->GetQueue(), FramesInFlight);
        if (!timer.has_value())
            return std::unexpected(timer.error());

        auto state = std::make_unique<State>(std::move(*device), std::move(*commandQueue), std::move(*swapChain),
                                             std::move(*descriptorHeap), std::move(*shadowPipeline), std::move(*meshPipeline),
                                             std::move(*markPipeline), std::move(*tapePipeline),
                                             std::move(*toneMappingPipeline), std::move(*timer));
        if (const auto created = state->CreateCommandLists(); !created.has_value())
            return std::unexpected(created.error());

        std::expected<std::unique_ptr<DebugInterfaceRenderer>, std::string> debugInterface =
            DebugInterfaceRenderer::Create(state->device.GetDevice(), state->commandQueue.GetQueue(), state->descriptorHeap,
                                           static_cast<int>(FramesInFlight), SwapChain::Format);
        if (!debugInterface.has_value())
            return std::unexpected(debugInterface.error());

        state->debugInterface = std::move(*debugInterface);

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
        m_state->swapChain.WaitUntilReady();
    }

    std::expected<ModelHandle, std::string> RenderSystem::AddModel(ModelData data, std::string_view name)
    {
        std::expected<ModelHandle, std::string> model = m_state->AddModel(std::move(data), name);
        if (!model.has_value())
            return std::unexpected(m_state->ExplainFailure(model.error()));

        return model;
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
}
