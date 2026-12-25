#pragma once

#include <directx/d3d12.h>
#include <wrl/client.h>

#include <expected>
#include <string>
#include <string_view>

namespace SmallCaliber::Renderer
{
    // Everything the video card has to know before it can draw: the shaders and all settings around them, checked and
    // translated for the card in advance. Drawing in another way needs another pipeline.
    class GraphicsPipeline
    {
    public:
        // Loads the compiled stages of a shader: "Triangle" stands for Shaders/Triangle.hlsl. The format is the one of
        // the view that is drawn into.
        [[nodiscard]] static std::expected<GraphicsPipeline, std::string> Create(ID3D12Device* device,
                                                                                 std::string_view shaderName,
                                                                                 DXGI_FORMAT renderTargetFormat);

        // Everything drawn after this call is drawn with the pipeline.
        void Bind(ID3D12GraphicsCommandList* commandList) const;

    private:
        GraphicsPipeline(Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature,
                         Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState) noexcept;

        Microsoft::WRL::ComPtr<ID3D12RootSignature> m_rootSignature;
        Microsoft::WRL::ComPtr<ID3D12PipelineState> m_pipelineState;
    };
}
