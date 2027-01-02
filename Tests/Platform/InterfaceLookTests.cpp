#include "Platform/InterfaceLook.h"

#include <gtest/gtest.h>
#include <imgui.h>

#include <algorithm>

namespace SmallCaliber::Platform
{
    namespace
    {
        // A frame without windows, in which a test draws over everything.
        class InterfaceLookTests : public testing::Test
        {
        protected:
            InterfaceLookTests()
            {
                ImGuiIO& io = ImGui::GetIO();
                io.IniFilename = nullptr;
                io.DisplaySize = ImVec2(100.0f, 100.0f);
                io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
                ApplyLook(ImGui::GetStyle());
                ImGui::NewFrame();
            }

            ~InterfaceLookTests() override
            {
                ImGui::EndFrame();
                ImGui::DestroyContext(context);
            }

            void Paint()
            {
                ImDrawData data;
                data.CmdLists.push_back(ImGui::GetForegroundDrawList());
                PaintGradients(data);
            }

            ImGuiContext* context = ImGui::CreateContext();
        };

        int GetGreen(ImU32 color)
        {
            return static_cast<int>((color >> IM_COL32_G_SHIFT) & 0xFF);
        }
    }

    TEST_F(InterfaceLookTests, EveryShapeHasItsOwnGradientFromLightToDark)
    {
        ImDrawList& list = *ImGui::GetForegroundDrawList();
        const ImU32 button = ImGui::GetColorU32(ImGuiCol_Button);
        list.AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(20.0f, 10.0f), button);
        list.AddRectFilled(ImVec2(0.0f, 50.0f), ImVec2(20.0f, 60.0f), button);

        Paint();

        ASSERT_EQ(list.VtxBuffer.Size, 8);
        EXPECT_GT(GetGreen(list.VtxBuffer[0].col), GetGreen(list.VtxBuffer[2].col));
        EXPECT_EQ(list.VtxBuffer[0].col, list.VtxBuffer[4].col);
        EXPECT_EQ(list.VtxBuffer[2].col, list.VtxBuffer[6].col);
    }

    TEST_F(InterfaceLookTests, NoCornerOfARoundShapeIsForgotten)
    {
        ImDrawList& list = *ImGui::GetForegroundDrawList();
        const ImU32 button = ImGui::GetColorU32(ImGuiCol_Button);
        for (const float top : {0.0f, 50.0f})
            list.AddRectFilled(ImVec2(0.0f, top), ImVec2(60.0f, top + 30.0f), button, 12.0f);

        Paint();

        for (const ImDrawVert& corner : list.VtxBuffer)
            EXPECT_NE(corner.col & ~IM_COL32_A_MASK, button & ~IM_COL32_A_MASK);
    }

    TEST_F(InterfaceLookTests, ShapesInAnotherOrderArePaintedToo)
    {
        ImDrawList& list = *ImGui::GetForegroundDrawList();
        const ImU32 button = ImGui::GetColorU32(ImGuiCol_Button);
        for (const float top : {0.0f, 30.0f, 60.0f})
            list.AddRectFilled(ImVec2(0.0f, top), ImVec2(20.0f, top + 10.0f), button);
        ASSERT_EQ(list.IdxBuffer.Size, 18);
        std::ranges::rotate(list.IdxBuffer, list.IdxBuffer.begin() + 12); // Now the last one is the first

        Paint();

        EXPECT_EQ(list.VtxBuffer[0].col, list.VtxBuffer[4].col);
        EXPECT_EQ(list.VtxBuffer[0].col, list.VtxBuffer[8].col);
        EXPECT_NE(list.VtxBuffer[0].col, button);
    }

    TEST_F(InterfaceLookTests, OrdinaryColorsStay)
    {
        ImDrawList& list = *ImGui::GetForegroundDrawList();
        const ImU32 red = IM_COL32(255, 90, 77, 120);
        list.AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(20.0f, 10.0f), red);

        Paint();

        for (const ImDrawVert& corner : list.VtxBuffer)
            EXPECT_EQ(corner.col, red);
    }

    TEST_F(InterfaceLookTests, TransparentShapeStaysTransparent)
    {
        ImDrawList& list = *ImGui::GetForegroundDrawList();
        list.AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(20.0f, 10.0f), ImGui::GetColorU32(ImGuiCol_Button, 0.5f));

        Paint();

        EXPECT_NEAR(static_cast<double>(list.VtxBuffer[0].col >> IM_COL32_A_SHIFT), 127.0, 1.0);
    }
}
