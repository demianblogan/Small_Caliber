#pragma once

#include "Renderer/ShaderConstants.h"

#include <directx/d3d12.h>
#include <wrl/client.h>

#include <expected>
#include <span>
#include <string>
#include <string_view>

namespace SmallCaliber::Renderer
{
    struct GraphicsPipelineDescription
    {
        // "Mesh" stands for Shaders/Mesh.hlsl.
        std::string_view shaderName;

        // What a vertex consists of. Empty if the vertex shader needs no buffer.
        std::span<const D3D12_INPUT_ELEMENT_DESC> inputLayout;

        // The new color covers the old one only as much as its alpha says, and nothing is hidden behind it.
        bool isTransparent = false;

        // The new color is added to the old one, of which the alpha takes something away. Nothing is hidden behind it.
        bool isGlowing = false;

        // Like isTransparent, but the pixel shader says for each channel by itself how much of it covers the old one, with a
        // second color.
        bool hasCoverageByChannel = false;

        // The depth of the same things was drawn before. Only what is seen in the end is drawn, and the depth stays as it is.
        bool isDepthKnown = false;

        // The formats of the views that are drawn into. Without a format of the depth, everything is drawn over what is there.
        // Without a format of the colors only the depth is drawn, and the shader has no pixel stage.
        DXGI_FORMAT renderTargetFormat = DXGI_FORMAT_UNKNOWN;
        DXGI_FORMAT depthFormat = DXGI_FORMAT_UNKNOWN;
    };

    // Everything the video card has to know before it can draw: the shaders and all settings around them, checked and
    // translated for the card in advance. Drawing in another way needs another pipeline.
    class GraphicsPipeline
    {
    public:
        // Loads the compiled stages of the shader.
        [[nodiscard]] static std::expected<GraphicsPipeline, std::string> Create(
            ID3D12Device* device, const GraphicsPipelineDescription& description);

        // Everything drawn after this call is drawn with the pipeline. The descriptor heap must be bound before.
        void Bind(ID3D12GraphicsCommandList* commandList) const;

        // These give values to the shaders for everything drawn after the call. The pipeline must be bound.
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const BatchConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const CameraConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const SunConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const OcclusionConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const TapeConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const ShadowTilesConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const AmbientOcclusionConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const AmbientOcclusionBlurConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const TemporalAntiAliasingConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const GlowConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const SoftEffectsConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const BloomBlurConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const ToneMappingConstants& constants);
        static void SetConstants(ID3D12GraphicsCommandList* commandList, const TrackMapConstants& constants);
        static void SetSky(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS address);    // Of SkyConstants
        static void SetGround(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS address); // Of GroundConstants
        static void SetInstances(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS address);

    private:
        GraphicsPipeline(Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature,
                         Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState) noexcept;

        Microsoft::WRL::ComPtr<ID3D12RootSignature> m_rootSignature;
        Microsoft::WRL::ComPtr<ID3D12PipelineState> m_pipelineState;
    };
}
