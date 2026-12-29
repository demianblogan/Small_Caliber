#include "Editor/LevelsWindow.h"

#include <imgui.h>

#include <format>
#include <utility>

namespace SmallCaliber::Editor
{
    void LevelsWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool LevelsWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    std::optional<LevelsWindow::Request> LevelsWindow::Draw(const Gameplay::LevelCatalog& catalog,
                                                            const std::string& currentLevel)
    {
        using Kind = Request::Kind;

        if (!m_isVisible)
            return std::nullopt;

        std::optional<Request> request;
        const float fontSize = ImGui::GetFontSize();
        const ImVec2 corner = ImGui::GetMainViewport()->WorkPos;
        constexpr float WidthOfTools = 7.0f;
        ImGui::SetNextWindowPos(ImVec2(corner.x + fontSize * WidthOfTools, corner.y + fontSize * 0.5f),
                                ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(fontSize * 24.0f, 0.0f));
        if (ImGui::Begin("Levels###List of Levels", &m_isVisible, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse))
        {
            const float buttonSize = ImGui::GetFrameHeight();
            const float buttonDistance = buttonSize + ImGui::GetStyle().ItemSpacing.x;

            // The name takes all the room that the buttons at the right leave.
            const auto drawName = [&](const std::string& label, const std::string& name, int buttonCount)
            {
                const float width = ImGui::GetContentRegionAvail().x - buttonDistance * static_cast<float>(buttonCount);
                ImGui::AlignTextToFramePadding();
                if (ImGui::Selectable(label.c_str(), name == currentLevel, ImGuiSelectableFlags_None,
                                      ImVec2(width, buttonSize)) &&
                    name != currentLevel)
                    request = Request{.kind = Kind::Open, .name = name, .campaign = {}};
            };
            const auto drawButton = [&](const char* label, const char* tooltip, bool isEnabled)
            {
                ImGui::SameLine();
                ImGui::BeginDisabled(!isEnabled);
                const bool isPressed = ImGui::Button(label, ImVec2(buttonSize, buttonSize));
                ImGui::EndDisabled();
                ImGui::SetItemTooltip("%s", tooltip);

                return isPressed;
            };

            ImGui::SeparatorText("Campaign");
            for (std::size_t index = 0; index < catalog.campaign.size(); ++index)
            {
                const std::string& name = catalog.campaign[index];
                std::vector<std::string> campaign = catalog.campaign;
                ImGui::PushID(name.c_str());
                drawName(std::format("{}. {}", index + 1, name), name, 3);
                bool isChanged = false;
                if (drawButton("^", "Play it earlier", index > 0))
                {
                    std::swap(campaign[index], campaign[index - 1]);
                    isChanged = true;
                }
                if (drawButton("v", "Play it later", index + 1 < campaign.size()))
                {
                    std::swap(campaign[index], campaign[index + 1]);
                    isChanged = true;
                }
                if (drawButton("-", "Take it out of the campaign. The level itself stays", campaign.size() > 1))
                {
                    campaign.erase(campaign.begin() + static_cast<std::ptrdiff_t>(index));
                    isChanged = true;
                }
                ImGui::PopID();
                if (isChanged)
                    request = Request{.kind = Kind::ChangeCampaign, .name = {}, .campaign = std::move(campaign)};
            }

            ImGui::SeparatorText("Other Levels");
            for (const std::string& name : catalog.otherLevels)
            {
                ImGui::PushID(name.c_str());
                drawName(name, name, 1);
                if (drawButton("+", "Add it to the end of the campaign", true))
                {
                    std::vector<std::string> campaign = catalog.campaign;
                    campaign.push_back(name);
                    request = Request{.kind = Kind::ChangeCampaign, .name = {}, .campaign = std::move(campaign)};
                }
                ImGui::PopID();
            }

            ImGui::SeparatorText("New Name");
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##New Name", "Letters and digits", m_newName.data(), m_newName.size());
            const std::string newName(m_newName.data());
            const auto drawNameButton = [&](const char* label, const char* tooltip, Kind kind, bool isPossible)
            {
                ImGui::BeginDisabled(newName.empty() || !isPossible);
                if (ImGui::Button(label))
                    request = Request{.kind = kind, .name = newName, .campaign = {}};
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_ForTooltip))
                    ImGui::SetTooltip("%s", tooltip);
            };

            drawNameButton("New", "An empty meadow with this name", Kind::Create, true);
            ImGui::SameLine();
            drawNameButton("Copy", "The open level under this name, with the changes that are not saved yet", Kind::Copy,
                           true);
            ImGui::SameLine();
            const bool isRenamingPossible = currentLevel != Gameplay::TestLevelName;
            drawNameButton("Rename",
                           isRenamingPossible ? "Gives the open level this name"
                                              : "The measurements need this level under its name",
                           Kind::Rename, isRenamingPossible);
        }
        ImGui::End();

        if (request.has_value() && !request->name.empty() && request->kind != Kind::Open)
            m_newName.fill('\0');

        return request;
    }
}
