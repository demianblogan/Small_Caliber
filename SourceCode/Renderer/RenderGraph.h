#pragma once

#include "Platform/DisplayResolutions.h"
#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/GPUTimer.h"
#include "Renderer/RenderTexture.h"
#include "Renderer/TextureTransitions.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Renderer
{
    // Stands for a texture of the graph, in the frame in which it was added.
    struct GraphTexture
    {
        std::uint32_t index = 0;
    };

    // One step of a frame: what it draws into and what its shaders read.
    struct RenderPassDescription
    {
        std::string name; // Shown in RenderDoc and PIX

        // All targets of a pass have the same size. A pass that writes only into buffers has none, and it has to say by itself
        // how their use changes.
        std::optional<GraphTexture> colorTarget;
        std::optional<GraphTexture> depthTarget;

        // Takes the place of the targets in a pass of compute shaders. The pass has to fill all of it: it is not cleared.
        std::optional<GraphTexture> computeOutput;

        std::vector<GraphTexture> inputs;
    };

    // A frame as a list of passes. Every pass says what it draws into and what it reads, and the graph does the rest: it
    // makes the textures, tells the video card how their use changes, binds the targets and clears them.
    //
    // The list is written anew for every frame, so a pass that is not needed is simply not added. The passes run in the
    // order in which they were added. The textures stay between frames, see AddTexture().
    class RenderGraph
    {
    public:
        using RecordFunction = std::function<void()>;

        // The video card may still work on this many earlier frames.
        explicit RenderGraph(std::size_t framesInFlight) noexcept;

        // Forgets the passes of the last frame.
        void StartFrame();

        // The first pass that draws into the texture finds it cleared. The name must be different from the others in the
        // frame.
        //
        // A texture that is only read still has the content of the last frame, if HasLastContent() says so.
        [[nodiscard]] GraphTexture AddTexture(std::string_view name, const RenderTextureDescription& description);

        // Whether the last frame had a texture with this name and this description.
        [[nodiscard]] bool HasLastContent(std::string_view name, const RenderTextureDescription& description) const;

        // The picture of the swap chain. It is not cleared, and it is ready to be shown after the last pass.
        [[nodiscard]] GraphTexture AddBackBuffer(ID3D12Resource* resource, D3D12_CPU_DESCRIPTOR_HANDLE target,
                                                 Platform::WindowSize size);

        // The function writes the commands of the pass and is called in Execute(). The targets are bound then, and the
        // viewport covers all of them.
        void AddPass(RenderPassDescription description, RecordFunction record);

        // Where shaders find a texture in the descriptor heap. Only inside of a pass that has it among its inputs.
        [[nodiscard]] UINT GetDescriptorIndex(GraphTexture texture) const;

        // For libraries that make their own descriptors. Only inside of a pass that uses the texture.
        [[nodiscard]] ID3D12Resource* GetResource(GraphTexture texture) const;

        // Writes the commands of all passes. The descriptor heap must be bound, stay where it is and live longer than the
        // graph. The video card must be done with the frame that was "framesInFlight" frames ago. The timer must have been
        // started for the frame with this index, and measures every pass.
        [[nodiscard]] std::expected<void, std::string> Execute(const Device& device, DescriptorHeap& descriptorHeap,
                                                               ID3D12GraphicsCommandList* commandList, GPUTimer& timer,
                                                               std::size_t frameIndex);

    private:
        struct Pass
        {
            RenderPassDescription description;
            RecordFunction record;
        };

        struct FrameTexture
        {
            std::string name;
            RenderTextureDescription description;

            // Of the back buffer they are given, of the others they are known when the texture is made.
            ID3D12Resource* resource = nullptr;
            D3D12_CPU_DESCRIPTOR_HANDLE target{};

            bool isBackBuffer = false;
            bool needToClear = false;
            std::size_t storedIndex = 0; // In m_storedTextures, not for the back buffer
        };

        // A texture on the video card, kept for the next frames.
        struct StoredTexture
        {
            std::string name;
            RenderTextureDescription description;
            RenderTexture texture;
            TextureUsage usage;
            std::uint64_t lastFrame = 0;
            bool isNew = false;
        };

        [[nodiscard]] std::expected<void, std::string> PrepareTextures(const Device& device, DescriptorHeap& descriptorHeap);
        void ChangeUsages(ID3D12GraphicsCommandList* commandList, const std::vector<TextureAccess>& accesses);

        // Direct3D wants a new texture that can be a target to be cleared once, even if only compute shaders write it.
        void PrepareComputeOutput(ID3D12GraphicsCommandList* commandList, GraphTexture output);

        void PrepareTargets(ID3D12GraphicsCommandList* commandList, const RenderPassDescription& description);
        void RecordPass(ID3D12GraphicsCommandList* commandList, const Pass& pass);
        void ClearNewTarget(ID3D12GraphicsCommandList* commandList, GraphTexture target);

        std::uint64_t m_framesInFlight;
        std::uint64_t m_frameNumber = 0;

        std::vector<Pass> m_passes;
        std::vector<FrameTexture> m_textures; // GraphTexture is an index in this list and in the next one
        std::vector<TextureUsage> m_usages;
        std::vector<StoredTexture> m_storedTextures;
    };
}
