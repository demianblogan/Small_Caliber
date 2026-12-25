#include "Renderer/RenderSystem.h"

#include "Core/Logging/Log.h"
#include "Renderer/CommandQueue.h"
#include "Renderer/Device.h"
#include "Renderer/DirectXError.h"
#include "Renderer/GraphicsPipeline.h"
#include "Renderer/Mesh.h"
#include "Renderer/ResourceUploader.h"
#include "Renderer/SwapChain.h"

#include <directx/d3dx12_barriers.h>
#include <directx/d3dx12_core.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <utility>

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

            // The card is done with the frame when the fence reaches this value.
            std::uint64_t fenceValue = 0;
        };
    }

    struct RenderSystem::State
    {
        Device device;
        CommandQueue commandQueue;
        SwapChain swapChain;
        GraphicsPipeline meshPipeline;
        Mesh cube;

        std::array<Frame, FramesInFlight> frames;
        std::size_t frameIndex = 0;
        ComPtr<ID3D12GraphicsCommandList> commandList;

        State(Device newDevice, CommandQueue newCommandQueue, SwapChain newSwapChain, GraphicsPipeline newMeshPipeline,
              Mesh newCube)
            : device(std::move(newDevice))
            , commandQueue(std::move(newCommandQueue))
            , swapChain(std::move(newSwapChain))
            , meshPipeline(std::move(newMeshPipeline))
            , cube(std::move(newCube))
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

        void RecordCommands() const
        {
            // A resource is always in one state, which says what it is used for. The card is told about every change.
            const CD3DX12_RESOURCE_BARRIER startDrawing = CD3DX12_RESOURCE_BARRIER::Transition(
                swapChain.GetBackBuffer(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
            commandList->ResourceBarrier(1, &startDrawing);

            const D3D12_CPU_DESCRIPTOR_HANDLE renderTarget = swapChain.GetRenderTarget();
            commandList->ClearRenderTargetView(renderTarget, BackgroundColor.data(), 0, nullptr);
            commandList->OMSetRenderTargets(1, &renderTarget, FALSE, nullptr);

            // The part of the picture that is drawn into: all of it. A new command list remembers none of these settings.
            const Platform::WindowSize size = swapChain.GetSize();
            const CD3DX12_VIEWPORT viewport(0.0f, 0.0f, static_cast<float>(size.width), static_cast<float>(size.height));
            const CD3DX12_RECT scissor(0, 0, size.width, size.height);
            commandList->RSSetViewports(1, &viewport);
            commandList->RSSetScissorRects(1, &scissor);

            meshPipeline.Bind(commandList.Get());
            cube.Draw(commandList.Get());

            const CD3DX12_RESOURCE_BARRIER startShowing = CD3DX12_RESOURCE_BARRIER::Transition(
                swapChain.GetBackBuffer(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
            commandList->ResourceBarrier(1, &startShowing);
        }

        std::expected<void, std::string> FitToWindow(Platform::WindowSize windowSize)
        {
            // A picture without pixels cannot exist. Then the old size stays: there is nothing to see anyway.
            const bool isEmpty = windowSize.width <= 0 || windowSize.height <= 0;
            if (isEmpty || windowSize == swapChain.GetSize())
                return {};

            if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
                return waited;

            return swapChain.Resize(device.GetDevice(), windowSize);
        }

        std::expected<void, std::string> DrawFrame()
        {
            Frame& frame = frames[frameIndex];

            // The commands recorded here two frames ago must be done before their memory is used again.
            if (const auto waited = commandQueue.WaitFor(frame.fenceValue); !waited.has_value())
                return waited;

            if (const auto reset = CheckResult("Reset of the command allocator", frame.commandAllocator->Reset());
                !reset.has_value())
                return reset;

            if (const auto reset =
                    CheckResult("Reset of the command list", commandList->Reset(frame.commandAllocator.Get(), nullptr));
                !reset.has_value())
                return reset;

            RecordCommands();

            if (const auto closed = CheckResult("Close of the command list", commandList->Close()); !closed.has_value())
                return closed;

            commandQueue.Execute(commandList.Get());

            if (const auto presented = swapChain.Present(); !presented.has_value())
                return presented;

            const std::expected<std::uint64_t, std::string> fenceValue = commandQueue.Signal();
            if (!fenceValue.has_value())
                return std::unexpected(fenceValue.error());

            frame.fenceValue = *fenceValue;
            frameIndex = (frameIndex + 1) % FramesInFlight;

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

        const GraphicsPipelineDescription meshPipelineDescription{
            .shaderName = "Mesh",
            .inputLayout = Mesh::GetInputLayout(),
            .renderTargetFormat = SwapChain::RenderTargetFormat,
        };
        std::expected<GraphicsPipeline, std::string> meshPipeline =
            GraphicsPipeline::Create(device->GetDevice(), meshPipelineDescription);
        if (!meshPipeline.has_value())
            return std::unexpected(meshPipeline.error());

        std::expected<ResourceUploader, std::string> uploader = ResourceUploader::Create(*device);
        if (!uploader.has_value())
            return std::unexpected(uploader.error());

        std::expected<Mesh, std::string> cube = Mesh::Create(*uploader, CreateCube(1.0f), "Cube");
        if (!cube.has_value())
            return std::unexpected(cube.error());

        if (const auto uploaded = uploader->Finish(*commandQueue); !uploaded.has_value())
            return std::unexpected(uploaded.error());

        auto state = std::make_unique<State>(std::move(*device), std::move(*commandQueue), std::move(*swapChain),
                                             std::move(*meshPipeline), std::move(*cube));
        if (const auto created = state->CreateCommandLists(); !created.has_value())
            return std::unexpected(created.error());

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

    std::expected<void, std::string> RenderSystem::DrawFrame(Platform::WindowSize windowSize)
    {
        std::expected<void, std::string> drawn = m_state->FitToWindow(windowSize);
        if (drawn.has_value())
            drawn = m_state->DrawFrame();

        if (!drawn.has_value())
            return std::unexpected(m_state->ExplainFailure(drawn.error()));

        return {};
    }
}
