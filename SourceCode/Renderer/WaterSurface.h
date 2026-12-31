#pragma once

#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/RenderTexture.h"
#include "Renderer/WaterPush.h"

#include <glm/vec2.hpp>

#include <array>
#include <cstdint>
#include <expected>
#include <span>
#include <string>

namespace SmallCaliber::Renderer
{
    // Lets the waves on the water run. A net of heights lies over what the camera sees; in every tick each height is pulled by
    // its neighbors, so waves run apart, come back from the banks and die away. See WaterSurface.hlsl.
    //
    // The net moves with the camera in whole cells. What leaves it is forgotten: nobody sees it.
    class WaterSurface
    {
    public:
        // The descriptor heap must stay where it is and live longer.
        [[nodiscard]] static std::expected<WaterSurface, std::string> Create(const Device& device,
                                                                             DescriptorHeap& descriptorHeap);

        // Makes the water calm, for a new level.
        void Erase() noexcept;

        // Plans the ticks of the frame. The middle is what the camera looks at, X and Z. The pushes are sorted by their ticks.
        void Prepare(glm::vec2 middle, std::uint32_t tickCount, std::span<const WaterPush> pushes);

        // For GroundConstants, after Prepare(): where shaders find the heights in the descriptor heap, and the first cell of
        // the net, along X and Z.
        [[nodiscard]] UINT GetDescriptorIndex() const;
        [[nodiscard]] glm::ivec2 GetFirstCell() const noexcept;

        // Calculates the planned ticks. The addresses are those of the pushes and of GroundConstants. The descriptor heap must
        // be bound. After it, everything else for compute shaders has to be bound anew.
        void Calculate(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS pushes,
                       D3D12_GPU_VIRTUAL_ADDRESS ground);

    private:
        // The pushes of one tick, as a part of the list.
        struct Step
        {
            std::uint32_t firstPush = 0;
            std::uint32_t pushCount = 0;
        };

        // After a break the game may have to catch up on some ticks. More than this many are left out.
        static constexpr std::size_t MaxStepCount = 8;

        WaterSurface(Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature,
                     Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState, std::array<RenderTexture, 2> textures,
                     std::array<UINT, 2> outputIndices) noexcept;

        Microsoft::WRL::ComPtr<ID3D12RootSignature> m_rootSignature;
        Microsoft::WRL::ComPtr<ID3D12PipelineState> m_pipelineState;

        // Every tick reads one of them and writes the other.
        std::array<RenderTexture, 2> m_textures;
        std::array<UINT, 2> m_outputIndices; // For writing, in the descriptor heap
        std::size_t m_current = 0;           // The one with the last planned tick

        glm::ivec2 m_firstCell{0};
        glm::ivec2 m_previousFirstCell{0};
        std::array<Step, MaxStepCount> m_steps;
        std::size_t m_stepCount = 0;
        std::uint32_t m_calmTickCount = 0; // Since the last push
        bool m_isErased = true;
        bool m_isNew = true; // The textures have not been used yet
    };
}
