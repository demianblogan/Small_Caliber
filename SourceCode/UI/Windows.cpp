#include "UI/Windows.h"

#include "Platform/InterfaceLook.h"

namespace SmallCaliber::UI
{
    namespace
    {
        // The library draws the title while the window begins, in the font of that moment.
        void PushTextFont()
        {
            ImGui::PushFont(ImGui::GetIO().Fonts->Fonts.front(), 0.0f);
        }
    }

    bool BeginWindow(const char* title, bool* isOpen, ImGuiWindowFlags flags)
    {
        ImGui::PushFont(Platform::GetHeadingFont(), 0.0f);
        const bool isSeen = ImGui::Begin(title, isOpen, flags);
        PushTextFont();

        return isSeen;
    }

    void EndWindow()
    {
        ImGui::PopFont();
        ImGui::End();
        ImGui::PopFont();
    }

    bool BeginDialog(const char* title, ImGuiWindowFlags flags)
    {
        ImGui::PushFont(Platform::GetHeadingFont(), 0.0f);
        if (!ImGui::BeginPopupModal(title, nullptr, flags))
        {
            ImGui::PopFont();
            return false;
        }
        PushTextFont();

        return true;
    }

    void EndDialog()
    {
        ImGui::PopFont();
        ImGui::EndPopup();
        ImGui::PopFont();
    }

    bool DrawSectionHeading(const char* name)
    {
        ImGui::PushFont(Platform::GetHeadingFont(), 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f); // It fades out towards the right
        const bool isOpen = ImGui::CollapsingHeader(name, ImGuiTreeNodeFlags_DefaultOpen);
        ImGui::PopStyleVar();
        ImGui::PopFont();

        return isOpen;
    }
}
