#include "Renderer/RenderGraph.h"

#include <directx/d3dx12_barriers.h>
#include <directx/d3dx12_core.h>

#include <algorithm>
#include <cassert>
#include <utility>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // Everything between its creation and its end is shown as one group in RenderDoc and PIX.
        class EventScope
        {
        public:
            EventScope(ID3D12GraphicsCommandList* commandList, const std::string& name)
                : m_commandList(commandList)
            {
                // Says that the name is ordinary text and not in the packed format of PIX.
                constexpr UINT TextFormat = 1;
                m_commandList->BeginEvent(TextFormat, name.c_str(), static_cast<UINT>(name.size() + 1));
            }

            EventScope(const EventScope&) = delete;
            EventScope& operator=(const EventScope&) = delete;

            ~EventScope()
            {
                m_commandList->EndEvent();
            }

        private:
            ID3D12GraphicsCommandList* m_commandList;
        };
    }

    RenderGraph::RenderGraph(std::size_t framesInFlight) noexcept
        : m_framesInFlight(framesInFlight)
    {}

    void RenderGraph::StartFrame()
    {
        m_passes.clear();
        m_textures.clear();
        m_usages.clear();
        ++m_frameNumber;
    }

    GraphTexture RenderGraph::AddTexture(std::string_view name, const RenderTextureDescription& description)
    {
        assert(!std::ranges::contains(m_textures, name, &FrameTexture::name));

        m_textures.push_back(FrameTexture{.name = std::string(name), .description = description, .needToClear = true});

        return GraphTexture{.index = static_cast<std::uint32_t>(m_textures.size() - 1)};
    }

    bool RenderGraph::HasLastContent(std::string_view name, const RenderTextureDescription& description) const
    {
        return std::ranges::any_of(
            m_storedTextures, [&](const StoredTexture& stored)
            { return stored.name == name && stored.description == description && stored.lastFrame + 1 == m_frameNumber; });
    }

    GraphTexture RenderGraph::AddBackBuffer(ID3D12Resource* resource, D3D12_CPU_DESCRIPTOR_HANDLE target,
                                            Platform::WindowSize size)
    {
        m_textures.push_back(FrameTexture{
            .name = "Back buffer",
            .description = {.size = size},
            .resource = resource,
            .target = target,
            .isBackBuffer = true,
        });

        return GraphTexture{.index = static_cast<std::uint32_t>(m_textures.size() - 1)};
    }

    void RenderGraph::AddPass(RenderPassDescription description, RecordFunction record)
    {
        assert(!description.computeOutput.has_value() ||
               (!description.colorTarget.has_value() && !description.depthTarget.has_value()));

        m_passes.push_back(Pass{.description = std::move(description), .record = std::move(record)});
    }

    UINT RenderGraph::GetDescriptorIndex(GraphTexture texture) const
    {
        // Otherwise the pass has forgotten to name it among its inputs.
        assert(m_usages[texture.index] == TextureUsage::ShaderInput);

        return m_storedTextures[m_textures[texture.index].storedIndex].texture.GetDescriptorIndex();
    }

    ID3D12Resource* RenderGraph::GetResource(GraphTexture texture) const
    {
        return m_textures[texture.index].resource;
    }

    std::expected<void, std::string> RenderGraph::Execute(const Device& device, DescriptorHeap& descriptorHeap,
                                                          ID3D12GraphicsCommandList* commandList, GPUTimer& timer,
                                                          std::size_t frameIndex)
    {
        if (const auto prepared = PrepareTextures(device, descriptorHeap); !prepared.has_value())
            return prepared;

        for (const Pass& pass : m_passes)
        {
            timer.StartPass(frameIndex, pass.description.name);
            RecordPass(commandList, pass);
            timer.FinishPass(commandList, frameIndex);
        }

        std::vector<TextureAccess> lastAccesses;
        for (std::uint32_t index = 0; index < m_textures.size(); ++index)
            if (m_textures[index].isBackBuffer)
                lastAccesses.push_back(TextureAccess{.texture = index, .usage = TextureUsage::Presenting});
        ChangeUsages(commandList, lastAccesses);

        // The next frame goes on from here.
        for (std::size_t index = 0; index < m_textures.size(); ++index)
            if (!m_textures[index].isBackBuffer)
                m_storedTextures[m_textures[index].storedIndex].usage = m_usages[index];

        return {};
    }

    std::expected<void, std::string> RenderGraph::PrepareTextures(const Device& device, DescriptorHeap& descriptorHeap)
    {
        // What no frame in work can use any more, for example after a change of the size. Before the indices are taken.
        std::erase_if(m_storedTextures,
                      [this](const StoredTexture& stored) { return stored.lastFrame + m_framesInFlight <= m_frameNumber; });

        for (FrameTexture& texture : m_textures)
        {
            if (texture.isBackBuffer)
            {
                m_usages.push_back(TextureUsage::Presenting);
                continue;
            }

            auto stored = std::ranges::find_if(
                m_storedTextures, [&texture](const StoredTexture& candidate)
                { return candidate.name == texture.name && candidate.description == texture.description; });
            if (stored == m_storedTextures.end())
            {
                std::expected<RenderTexture, std::string> created =
                    RenderTexture::Create(device, descriptorHeap, texture.description, texture.name);
                if (!created.has_value())
                    return std::unexpected(created.error());

                m_storedTextures.push_back(StoredTexture{
                    .name = texture.name,
                    .description = texture.description,
                    .texture = std::move(*created),
                    .usage = RenderTexture::GetFirstUsage(texture.description),
                });
                stored = m_storedTextures.end() - 1;
            }

            stored->isNew = stored->lastFrame == 0;
            stored->lastFrame = m_frameNumber;
            texture.storedIndex = static_cast<std::size_t>(stored - m_storedTextures.begin());
            texture.resource = stored->texture.GetResource();
            texture.target = stored->texture.GetTarget();
            m_usages.push_back(stored->usage);
        }

        return {};
    }

    void RenderGraph::ChangeUsages(ID3D12GraphicsCommandList* commandList, const std::vector<TextureAccess>& accesses)
    {
        std::vector<CD3DX12_RESOURCE_BARRIER> barriers;
        for (const TextureTransition& transition : PlanTransitions(accesses, m_usages))
            barriers.push_back(CD3DX12_RESOURCE_BARRIER::Transition(m_textures[transition.texture].resource,
                                                                    GetResourceState(transition.before),
                                                                    GetResourceState(transition.after)));

        // All at once: the card then waits only one time.
        if (!barriers.empty())
            commandList->ResourceBarrier(static_cast<UINT>(barriers.size()), barriers.data());
    }

    void RenderGraph::RecordPass(ID3D12GraphicsCommandList* commandList, const Pass& pass)
    {
        const EventScope eventScope(commandList, pass.description.name);
        const std::optional<GraphTexture>& color = pass.description.colorTarget;
        const std::optional<GraphTexture>& depth = pass.description.depthTarget;
        const std::optional<GraphTexture>& output = pass.description.computeOutput;

        const TextureUsage inputUsage = output.has_value() ? TextureUsage::ComputeInput : TextureUsage::ShaderInput;
        std::vector<TextureAccess> accesses;
        for (const GraphTexture input : pass.description.inputs)
            accesses.push_back(TextureAccess{.texture = input.index, .usage = inputUsage});
        if (color.has_value())
            accesses.push_back(TextureAccess{.texture = color->index, .usage = TextureUsage::ColorTarget});
        if (depth.has_value())
            accesses.push_back(TextureAccess{.texture = depth->index, .usage = TextureUsage::DepthTarget});
        if (output.has_value())
        {
            PrepareComputeOutput(commandList, *output);
            accesses.push_back(TextureAccess{.texture = output->index, .usage = TextureUsage::ComputeOutput});
        }
        ChangeUsages(commandList, accesses);

        if (color.has_value() || depth.has_value())
            PrepareTargets(commandList, pass.description);

        pass.record();
    }

    void RenderGraph::PrepareComputeOutput(ID3D12GraphicsCommandList* commandList, GraphTexture output)
    {
        FrameTexture& texture = m_textures[output.index];
        StoredTexture& stored = m_storedTextures[texture.storedIndex];
        if (stored.isNew)
        {
            ChangeUsages(commandList, {TextureAccess{.texture = output.index, .usage = TextureUsage::ColorTarget}});
            stored.texture.Clear(commandList);
        }

        // Later passes that draw into it keep what the compute shaders have written.
        texture.needToClear = false;
    }

    void RenderGraph::PrepareTargets(ID3D12GraphicsCommandList* commandList, const RenderPassDescription& description)
    {
        const std::optional<GraphTexture>& color = description.colorTarget;
        const std::optional<GraphTexture>& depth = description.depthTarget;
        if (color.has_value())
            ClearNewTarget(commandList, *color);
        if (depth.has_value())
            ClearNewTarget(commandList, *depth);

        const D3D12_CPU_DESCRIPTOR_HANDLE* colorView = color.has_value() ? &m_textures[color->index].target : nullptr;
        const D3D12_CPU_DESCRIPTOR_HANDLE* depthView = depth.has_value() ? &m_textures[depth->index].target : nullptr;
        commandList->OMSetRenderTargets(color.has_value() ? 1 : 0, colorView, FALSE, depthView);

        // The part of the target that is drawn into: all of it.
        const Platform::WindowSize size = m_textures[color.has_value() ? color->index : depth->index].description.size;
        assert(!depth.has_value() || m_textures[depth->index].description.size == size);
        const CD3DX12_VIEWPORT viewport(0.0f, 0.0f, static_cast<float>(size.width), static_cast<float>(size.height));
        const CD3DX12_RECT scissor(0, 0, size.width, size.height);
        commandList->RSSetViewports(1, &viewport);
        commandList->RSSetScissorRects(1, &scissor);
    }

    void RenderGraph::ClearNewTarget(ID3D12GraphicsCommandList* commandList, GraphTexture target)
    {
        FrameTexture& texture = m_textures[target.index];
        if (!texture.needToClear)
            return;

        m_storedTextures[texture.storedIndex].texture.Clear(commandList);
        texture.needToClear = false;
    }
}
