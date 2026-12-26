#include "Renderer/RenderSystem.h"

#include "Core/Logging/Log.h"
#include "Renderer/Camera.h"
#include "Renderer/CommandQueue.h"
#include "Renderer/DebugInterfaceRenderer.h"
#include "Renderer/DepthBuffer.h"
#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/DirectXError.h"
#include "Renderer/DrawList.h"
#include "Renderer/GPUTimer.h"
#include "Renderer/GraphicsPipeline.h"
#include "Renderer/InstanceBuffer.h"
#include "Renderer/Mesh.h"
#include "Renderer/Model.h"
#include "Renderer/ResourceUploader.h"
#include "Renderer/SwapChain.h"

#include <directx/d3dx12_barriers.h>
#include <directx/d3dx12_core.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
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

        // In linear numbers. On the screen this is the color (60, 110, 160).
        constexpr std::array BackgroundColor{0.045f, 0.156f, 0.352f, 1.0f};

        // What a frame needs for itself, because the previous one may still be in work.
        struct Frame
        {
            // The memory of the recorded commands. It may be cleared only when the card has run them.
            ComPtr<ID3D12CommandAllocator> commandAllocator;

            // Where the things of the frame are.
            InstanceBuffer instances;
            InstanceBuffer marks;
            InstanceBuffer tape;

            // The card is done with the frame when the fence reaches this value.
            std::uint64_t fenceValue = 0;
        };
    }

    struct RenderSystem::State
    {
        Device device;
        CommandQueue commandQueue;
        SwapChain swapChain;
        DepthBuffer depthBuffer;
        DescriptorHeap descriptorHeap;
        GraphicsPipeline meshPipeline;
        GraphicsPipeline markPipeline;
        GraphicsPipeline tapePipeline;
        GPUTimer timer;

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

        State(Device newDevice, CommandQueue newCommandQueue, SwapChain newSwapChain, DepthBuffer newDepthBuffer,
              DescriptorHeap newDescriptorHeap, GraphicsPipeline newMeshPipeline, GraphicsPipeline newMarkPipeline,
              GraphicsPipeline newTapePipeline, GPUTimer newTimer)
            : device(std::move(newDevice))
            , commandQueue(std::move(newCommandQueue))
            , swapChain(std::move(newSwapChain))
            , depthBuffer(std::move(newDepthBuffer))
            , descriptorHeap(std::move(newDescriptorHeap))
            , meshPipeline(std::move(newMeshPipeline))
            , markPipeline(std::move(newMarkPipeline))
            , tapePipeline(std::move(newTapePipeline))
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
        void DrawRectangles(const GraphicsPipeline& pipeline, const InstanceBuffer& buffer, std::size_t count,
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

        void RecordCommands(const Scene& scene) const
        {
            // A resource is always in one state, which says what it is used for. The card is told about every change.
            const CD3DX12_RESOURCE_BARRIER startDrawing = CD3DX12_RESOURCE_BARRIER::Transition(
                swapChain.GetBackBuffer(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
            commandList->ResourceBarrier(1, &startDrawing);

            const D3D12_CPU_DESCRIPTOR_HANDLE renderTarget = swapChain.GetRenderTarget();
            commandList->ClearRenderTargetView(renderTarget, BackgroundColor.data(), 0, nullptr);

            const D3D12_CPU_DESCRIPTOR_HANDLE depthView = depthBuffer.GetView();
            commandList->ClearDepthStencilView(depthView, D3D12_CLEAR_FLAG_DEPTH, DepthBuffer::FarthestDepth, 0, 0, nullptr);
            commandList->OMSetRenderTargets(1, &renderTarget, FALSE, &depthView);

            // The part of the picture that is drawn into: all of it. A new command list remembers none of these settings.
            const Platform::WindowSize size = swapChain.GetSize();
            const CD3DX12_VIEWPORT viewport(0.0f, 0.0f, static_cast<float>(size.width), static_cast<float>(size.height));
            const CD3DX12_RECT scissor(0, 0, size.width, size.height);
            commandList->RSSetViewports(1, &viewport);
            commandList->RSSetScissorRects(1, &scissor);

            // Before the pipeline, because its shaders take textures from the heap.
            descriptorHeap.Bind(commandList.Get());
            meshPipeline.Bind(commandList.Get());
            const CameraConstants cameraConstants{
                .viewProjection = CalculateViewProjection(scene.camera, viewport.Width / viewport.Height),
                .position = scene.camera.position,
            };
            GraphicsPipeline::SetConstants(commandList.Get(), cameraConstants);
            GraphicsPipeline::SetInstances(commandList.Get(), frames[frameIndex].instances.GetAddress());
            for (const DrawBatch& batch : drawList.batches)
                models[batch.model].Draw(commandList.Get(), batch);
            DrawRectangles(tapePipeline, frames[frameIndex].tape, scene.tape.size(), cameraConstants);

            // The marks and the interface go over the scene and need no depth.
            const D3D12_CPU_DESCRIPTOR_HANDLE interfaceTarget = swapChain.GetInterfaceTarget();
            commandList->OMSetRenderTargets(1, &interfaceTarget, FALSE, nullptr);
            DrawRectangles(markPipeline, frames[frameIndex].marks, scene.marks.size(), cameraConstants);
            debugInterface->Draw(commandList.Get());

            const CD3DX12_RESOURCE_BARRIER startShowing = CD3DX12_RESOURCE_BARRIER::Transition(
                swapChain.GetBackBuffer(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
            commandList->ResourceBarrier(1, &startShowing);
        }

        std::expected<void, std::string> SetPictureSize(Platform::WindowSize pictureSize)
        {
            // A picture without pixels cannot exist. Then the old size stays: there is nothing to see anyway.
            const bool isEmpty = pictureSize.width <= 0 || pictureSize.height <= 0;
            if (isEmpty || pictureSize == swapChain.GetSize())
                return {};

            if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                return waited;

            if (const auto resized = swapChain.Resize(device.GetDevice(), pictureSize); !resized.has_value())
                return resized;

            // A depth buffer cannot change its size, so a new one takes its place.
            std::expected<DepthBuffer, std::string> newDepthBuffer = DepthBuffer::Create(device, pictureSize);
            if (!newDepthBuffer.has_value())
                return std::unexpected(newDepthBuffer.error());

            depthBuffer = std::move(*newDepthBuffer);

            return {};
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

            if (const auto reset = CheckResult("Reset of the command allocator", frame.commandAllocator->Reset());
                !reset.has_value())
                return reset;

            if (const auto reset =
                    CheckResult("Reset of the command list", commandList->Reset(frame.commandAllocator.Get(), nullptr));
                !reset.has_value())
                return reset;

            timer.Start(commandList.Get(), frameIndex);
            RecordCommands(scene);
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

        std::expected<DepthBuffer, std::string> depthBuffer = DepthBuffer::Create(*device, window.GetSizeInPixels());
        if (!depthBuffer.has_value())
            return std::unexpected(depthBuffer.error());

        std::expected<DescriptorHeap, std::string> descriptorHeap = DescriptorHeap::Create(device->GetDevice());
        if (!descriptorHeap.has_value())
            return std::unexpected(descriptorHeap.error());

        const GraphicsPipelineDescription meshPipelineDescription{
            .shaderName = "Mesh",
            .inputLayout = Mesh::GetInputLayout(),
            .renderTargetFormat = SwapChain::RenderTargetFormat,
            .depthFormat = DepthBuffer::Format,
        };
        std::expected<GraphicsPipeline, std::string> meshPipeline =
            GraphicsPipeline::Create(device->GetDevice(), meshPipelineDescription);
        if (!meshPipeline.has_value())
            return std::unexpected(meshPipeline.error());

        const GraphicsPipelineDescription markPipelineDescription{
            .shaderName = "Mark",
            .inputLayout = {},
            .isTransparent = true,
            .renderTargetFormat = SwapChain::InterfaceTargetFormat,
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
            .renderTargetFormat = SwapChain::RenderTargetFormat,
            .depthFormat = DepthBuffer::Format,
        };
        std::expected<GraphicsPipeline, std::string> tapePipeline =
            GraphicsPipeline::Create(device->GetDevice(), tapePipelineDescription);
        if (!tapePipeline.has_value())
            return std::unexpected(tapePipeline.error());

        std::expected<GPUTimer, std::string> timer = GPUTimer::Create(*device, commandQueue->GetQueue(), FramesInFlight);
        if (!timer.has_value())
            return std::unexpected(timer.error());

        auto state = std::make_unique<State>(std::move(*device), std::move(*commandQueue), std::move(*swapChain),
                                             std::move(*depthBuffer), std::move(*descriptorHeap), std::move(*meshPipeline),
                                             std::move(*markPipeline), std::move(*tapePipeline), std::move(*timer));
        if (const auto created = state->CreateCommandLists(); !created.has_value())
            return std::unexpected(created.error());

        std::expected<std::unique_ptr<DebugInterfaceRenderer>, std::string> debugInterface =
            DebugInterfaceRenderer::Create(state->device.GetDevice(), state->commandQueue.GetQueue(), state->descriptorHeap,
                                           static_cast<int>(FramesInFlight), SwapChain::InterfaceTargetFormat);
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
