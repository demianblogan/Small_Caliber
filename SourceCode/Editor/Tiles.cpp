#include "Editor/Tiles.h"

#include "Platform/InterfaceLook.h"

#include <imgui.h>

#include <algorithm>
#include <cstddef>

namespace SmallCaliber::Editor
{
    namespace
    {
        // In heights of the text.
        constexpr float PictureSize = 5.0f;
        constexpr float FrameSize = 0.2f; // Around the picture

        float CalculateButtonSize()
        {
            return ImGui::GetFontSize() * (PictureSize + FrameSize * 2.0f);
        }

        float CalculateTileWidth(const Tile& tile)
        {
            return std::max(CalculateButtonSize(), ImGui::CalcTextSize(tile.name.c_str()).x);
        }
    }

    int CountTileRows(std::span<const Tile> tiles, float width)
    {
        const float distance = ImGui::GetStyle().ItemSpacing.x;
        int count = 1;
        float used = 0.0f;
        for (const Tile& tile : tiles)
        {
            const float tileWidth = CalculateTileWidth(tile);
            if (used > 0.0f && used + tileWidth > width)
            {
                ++count;
                used = 0.0f;
            }
            used += tileWidth + distance;
        }

        return count;
    }

    float CalculateTilesHeight(int rowCount)
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        const float tileHeight = CalculateButtonSize() + style.ItemSpacing.y + ImGui::GetTextLineHeight();

        return static_cast<float>(rowCount) * (tileHeight + style.ItemSpacing.y);
    }

    int DrawTiles(std::span<const Tile> tiles)
    {
        const float distance = ImGui::GetStyle().ItemSpacing.x;
        const float width = ImGui::GetContentRegionAvail().x;
        const ImVec2 size(ImGui::GetFontSize() * PictureSize, ImGui::GetFontSize() * PictureSize);

        const float frameSize = ImGui::GetFontSize() * FrameSize;

        int pressed = -1;
        float used = 0.0f;
        for (std::size_t index = 0; index < tiles.size(); ++index)
        {
            const Tile& tile = tiles[index];
            const float tileWidth = CalculateTileWidth(tile);
            if (used > 0.0f && used + tileWidth <= width)
                ImGui::SameLine();
            else
                used = 0.0f;
            used += tileWidth + distance;

            ImGui::PushID(static_cast<int>(index));
            ImGui::BeginGroup();
            const float start = ImGui::GetCursorPosX();
            const float buttonSize = CalculateButtonSize();
            ImGui::SetCursorPosX(start + (tileWidth - buttonSize) * 0.5f);
            if (tile.isChosen)
                Platform::PushChosenButton();
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(frameSize, frameSize));
            const bool isPressed = tile.picture.texture != 0
                                       ? ImGui::ImageButton("Picture", static_cast<ImTextureID>(tile.picture.texture), size,
                                                            ImVec2(tile.picture.start.x, tile.picture.start.y),
                                                            ImVec2(tile.picture.end.x, tile.picture.end.y))
                                       : ImGui::Button("##Picture", ImVec2(buttonSize, buttonSize));
            ImGui::PopStyleVar();
            if (tile.isChosen)
                Platform::PopChosenButton();
            if (isPressed)
                pressed = static_cast<int>(index);
            ImGui::SetCursorPosX(start + (tileWidth - ImGui::CalcTextSize(tile.name.c_str()).x) * 0.5f);
            ImGui::TextColored(ImGui::GetStyleColorVec4(tile.isChosen ? ImGuiCol_CheckMark : ImGuiCol_Text), "%s",
                               tile.name.c_str());
            ImGui::EndGroup();
            ImGui::PopID();
        }

        return pressed;
    }
}
