#include "Platform/InterfaceLook.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace SmallCaliber::Platform
{
    namespace
    {
        enum class Part
        {
            Panel,
            Bar,
            Title,
            Heading,
            HoveredRow,
            Button,
            HoveredButton,
            PressedButton,
            Chosen,
            Border,
            Count,
        };

        struct Gradient
        {
            ImU32 start; // Above or at the left
            ImU32 end;
            bool isHorizontal = false;
        };

        // In the order of the parts. The alpha is multiplied by the one of the shape.
        constexpr std::array<Gradient, static_cast<std::size_t>(Part::Count)> Gradients{{
            {IM_COL32(37, 88, 63, 255), IM_COL32(11, 26, 20, 255)},
            {IM_COL32(47, 110, 77, 255), IM_COL32(18, 48, 36, 255)},
            {IM_COL32(63, 154, 99, 255), IM_COL32(27, 74, 49, 255), true},
            {IM_COL32(55, 132, 87, 255), IM_COL32(22, 53, 39, 0), true},
            {IM_COL32(79, 174, 115, 255), IM_COL32(43, 119, 75, 60), true},
            {IM_COL32(60, 138, 91, 255), IM_COL32(33, 90, 58, 255)},
            {IM_COL32(79, 174, 115, 255), IM_COL32(43, 119, 75, 255)},
            {IM_COL32(53, 184, 98, 255), IM_COL32(37, 130, 70, 255)},
            {IM_COL32(143, 240, 166, 255), IM_COL32(53, 184, 98, 255)},
            {IM_COL32(104, 181, 135, 255), IM_COL32(47, 95, 71, 255)},
        }};

        constexpr ImU32 TextColor = IM_COL32(238, 248, 241, 255);
        constexpr ImU32 WeakTextColor = IM_COL32(157, 191, 172, 255);
        constexpr ImU32 ChosenTextColor = IM_COL32(6, 36, 15, 255);
        constexpr ImU32 AccentColor = IM_COL32(143, 240, 166, 255);
        constexpr ImU32 FieldColor = IM_COL32(7, 19, 14, 204);
        constexpr ImU32 HoveredFieldColor = IM_COL32(16, 42, 30, 220);
        constexpr ImU32 LineColor = IM_COL32(63, 127, 91, 255);

        // Dark and unusual colors, so that nothing else on the screen has one of them.
        constexpr ImU32 FirstMark = IM_COL32(3, 1, 7, 255);
        constexpr ImU32 ColorMask = ~static_cast<ImU32>(IM_COL32_A_MASK);

        constexpr ImU32 GetMark(Part part)
        {
            return FirstMark + (static_cast<ImU32>(part) << IM_COL32_G_SHIFT);
        }

        // Nothing for an ordinary color.
        const Gradient* FindGradient(ImU32 color)
        {
            const ImU32 number = ((color & ColorMask) - (FirstMark & ColorMask)) >> IM_COL32_G_SHIFT;
            const bool isMark =
                number < Gradients.size() && (GetMark(static_cast<Part>(number)) & ColorMask) == (color & ColorMask);

            return isMark ? &Gradients[number] : nullptr;
        }

        ImU32 Mix(const Gradient& gradient, float share, ImU32 alpha)
        {
            const auto mix = [&](int shift)
            {
                const auto start = static_cast<float>((gradient.start >> shift) & 0xFF);
                const auto end = static_cast<float>((gradient.end >> shift) & 0xFF);

                return static_cast<ImU32>(start + (end - start) * share + 0.5f);
            };

            return (mix(IM_COL32_R_SHIFT) << IM_COL32_R_SHIFT) | (mix(IM_COL32_G_SHIFT) << IM_COL32_G_SHIFT) |
                   (mix(IM_COL32_B_SHIFT) << IM_COL32_B_SHIFT) | (mix(IM_COL32_A_SHIFT) * alpha / 255 << IM_COL32_A_SHIFT);
        }

        void PaintShape(std::span<ImDrawVert> corners)
        {
            const ImU32 mark = corners.front().col & ColorMask;
            const Gradient* const gradient = FindGradient(mark);
            if (gradient == nullptr)
                return;

            const auto getPlace = [gradient](const ImDrawVert& corner)
            { return gradient->isHorizontal ? corner.pos.x : corner.pos.y; };
            const auto [lowest, highest] = std::ranges::minmax(corners, {}, getPlace);
            const float start = getPlace(lowest);
            const float length = std::max(getPlace(highest) - start, 1.0f);
            for (ImDrawVert& corner : corners)
                if ((corner.col & ColorMask) == mark)
                    corner.col = Mix(*gradient, (getPlace(corner) - start) / length,
                                     (corner.col & IM_COL32_A_MASK) >> IM_COL32_A_SHIFT);
        }

        ImFont* headingFont = nullptr; // There is only one Dear ImGui
    }

    void ApplyLook(ImGuiStyle& style)
    {
        const auto set = [&style](ImGuiCol color, ImU32 value)
        { style.Colors[color] = ImGui::ColorConvertU32ToFloat4(value); };

        set(ImGuiCol_Text, TextColor);
        set(ImGuiCol_TextDisabled, WeakTextColor);
        set(ImGuiCol_WindowBg, GetMark(Part::Panel));
        set(ImGuiCol_PopupBg, GetMark(Part::Panel));
        set(ImGuiCol_MenuBarBg, GetMark(Part::Bar));
        set(ImGuiCol_TitleBg, GetMark(Part::Title));
        set(ImGuiCol_TitleBgActive, GetMark(Part::Title));
        set(ImGuiCol_Border, GetMark(Part::Border));
        set(ImGuiCol_Button, GetMark(Part::Button));
        set(ImGuiCol_ButtonHovered, GetMark(Part::HoveredButton));
        set(ImGuiCol_ButtonActive, GetMark(Part::PressedButton));
        set(ImGuiCol_Header, GetMark(Part::Heading));
        set(ImGuiCol_HeaderHovered, GetMark(Part::HoveredRow));
        set(ImGuiCol_HeaderActive, GetMark(Part::HoveredRow));
        set(ImGuiCol_Tab, GetMark(Part::Button));
        set(ImGuiCol_TabHovered, GetMark(Part::HoveredButton));
        set(ImGuiCol_TabSelected, GetMark(Part::PressedButton));
        set(ImGuiCol_TabSelectedOverline, AccentColor);
        set(ImGuiCol_TabDimmed, GetMark(Part::Button));
        set(ImGuiCol_TabDimmedSelected, GetMark(Part::PressedButton));
        set(ImGuiCol_TabDimmedSelectedOverline, AccentColor);
        set(ImGuiCol_TableBorderStrong, LineColor);
        set(ImGuiCol_TableBorderLight, LineColor);
        set(ImGuiCol_FrameBg, FieldColor);
        set(ImGuiCol_FrameBgHovered, HoveredFieldColor);
        set(ImGuiCol_FrameBgActive, HoveredFieldColor);
        set(ImGuiCol_CheckboxSelectedBg, FieldColor);
        set(ImGuiCol_CheckMark, AccentColor);
        set(ImGuiCol_SliderGrab, GetMark(Part::Chosen));
        set(ImGuiCol_SliderGrabActive, AccentColor);
        set(ImGuiCol_Separator, LineColor);
        set(ImGuiCol_SeparatorHovered, AccentColor);
        set(ImGuiCol_SeparatorActive, AccentColor);
        set(ImGuiCol_ResizeGrip, LineColor);
        set(ImGuiCol_ResizeGripHovered, AccentColor);
        set(ImGuiCol_ResizeGripActive, AccentColor);
        set(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 40));
        set(ImGuiCol_ScrollbarGrab, LineColor);
        set(ImGuiCol_ScrollbarGrabHovered, IM_COL32(79, 174, 115, 255));
        set(ImGuiCol_ScrollbarGrabActive, AccentColor);
        set(ImGuiCol_TextSelectedBg, IM_COL32(53, 184, 98, 120));
        set(ImGuiCol_NavCursor, AccentColor);
        set(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 128)); // The usual one is glaring

        constexpr float Rounding = 8.0f;
        constexpr float RowRounding = 5.0f;

        style.WindowRounding = Rounding;
        style.PopupRounding = Rounding;
        style.FrameRounding = Rounding;
        style.GrabRounding = Rounding;
        style.ScrollbarRounding = Rounding;
        style.TabRounding = RowRounding;
        style.MenuItemRounding = RowRounding;
        style.SelectableRounding = RowRounding;
        style.FrameBorderSize = 1.0f;
        style.SeparatorTextBorderSize = 1.0f;
        style.GrabMinSize = 6.0f; // Narrow, because the number lies under it
        style.FramePadding = ImVec2(8.0f, 5.0f);
    }

    void PaintGradients(ImDrawData& data)
    {
        for (ImDrawList* const list : data.CmdLists)
            for (const ImDrawCmd& command : list->CmdBuffer)
            {
                if (command.UserCallback != nullptr || command.ElemCount == 0)
                    continue;

                // The corners of one shape lie next to each other. A triangle whose corners all lie elsewhere begins another
                // shape. That may also be an earlier one, because tables change the order of the drawing.
                const std::span corners(list->VtxBuffer.Data + command.VtxOffset,
                                        static_cast<std::size_t>(list->VtxBuffer.Size) - command.VtxOffset);
                const std::span indices(list->IdxBuffer.Data + command.IdxOffset, command.ElemCount);
                std::size_t first = indices.front();
                std::size_t last = first;
                for (std::size_t index = 0; index + 2 < indices.size(); index += 3)
                {
                    const auto [lowest, highest] = std::ranges::minmax(indices.subspan(index, 3));
                    if (lowest > last || highest < first)
                    {
                        PaintShape(corners.subspan(first, last - first + 1));
                        first = lowest;
                        last = highest;
                    }
                    first = std::min<std::size_t>(first, lowest); // A round shape does not begin with its first corner
                    last = std::max<std::size_t>(last, highest);
                }
                PaintShape(corners.subspan(first, last - first + 1));
            }
    }

    ImU32 GetBarColor() noexcept
    {
        return GetMark(Part::Bar);
    }

    void PushChosenButton()
    {
        ImGui::PushStyleColor(ImGuiCol_Button, GetMark(Part::Chosen));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, GetMark(Part::Chosen));
        ImGui::PushStyleColor(ImGuiCol_Text, ChosenTextColor);
    }

    void PopChosenButton()
    {
        ImGui::PopStyleColor(3);
    }

    void PushChosenRow()
    {
        ImGui::PushStyleColor(ImGuiCol_Header, GetMark(Part::Chosen));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, GetMark(Part::Chosen));
        ImGui::PushStyleColor(ImGuiCol_Text, ChosenTextColor);
    }

    void PopChosenRow()
    {
        ImGui::PopStyleColor(3);
    }

    void SetHeadingFont(ImFont* font) noexcept
    {
        headingFont = font;
    }

    ImFont* GetHeadingFont() noexcept
    {
        return headingFont;
    }
}
