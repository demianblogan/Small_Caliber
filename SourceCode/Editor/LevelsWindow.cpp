#include "Editor/LevelsWindow.h"

#include "Editor/LevelFiles.h"
#include "Platform/InterfaceLook.h"
#include "UI/Windows.h"

#include <imgui.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

namespace SmallCaliber::Editor
{
    namespace
    {
        std::string FindTitle(const Gameplay::LevelCatalog& catalog, const std::string& name)
        {
            const auto title = catalog.titles.find(name);

            return title != catalog.titles.end() ? title->second : name;
        }
    }

    void LevelsWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
        m_chosenLevel.clear();
    }

    bool LevelsWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    std::optional<LevelsWindow::Request> LevelsWindow::Draw(const Gameplay::LevelCatalog& catalog,
                                                            const std::string& currentLevel)
    {
        if (!m_isVisible)
            return std::nullopt;
        if (!catalog.titles.contains(m_chosenLevel))
            m_chosenLevel = currentLevel;

        constexpr ImGuiWindowFlags Flags =
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
        std::optional<Request> request;
        const float fontSize = ImGui::GetFontSize();
        const ImVec2 corner = ImGui::GetMainViewport()->WorkPos;
        ImGui::SetNextWindowPos(ImVec2(corner.x + fontSize, corner.y + fontSize), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(fontSize * 34.0f, 0.0f));
        if (UI::BeginWindow("Level list", &m_isVisible, Flags))
        {
            // The levels at the left, and at the right what can be done with the chosen one.
            if (ImGui::BeginTable("Levels", 2))
            {
                ImGui::TableSetupColumn("Names", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Buttons", ImGuiTableColumnFlags_WidthFixed, fontSize * 13.0f);
                ImGui::TableNextColumn();
                ImGui::SeparatorText("Campaign");
                for (const std::string& name : catalog.campaign)
                    DrawLevel(catalog, name, currentLevel);
                if (!catalog.otherLevels.empty())
                    ImGui::SeparatorText("Not in the campaign");
                for (const std::string& name : catalog.otherLevels)
                    DrawLevel(catalog, name, currentLevel);

                ImGui::TableNextColumn();
                DrawButtons(catalog, currentLevel, request);
                ImGui::EndTable();
            }

            ImGui::Separator();
            if (ImGui::Button("Create new level"))
                OpenDialog(Dialog::Create, {});
            DrawDialog(request);
        }
        UI::EndWindow();

        return request;
    }

    void LevelsWindow::DrawLevel(const Gameplay::LevelCatalog& catalog, const std::string& name,
                                 const std::string& currentLevel)
    {
        const auto place = std::ranges::find(catalog.campaign, name);
        std::string label = FindTitle(catalog, name);
        if (place != catalog.campaign.end())
            label = std::format("{}. {}", place - catalog.campaign.begin() + 1, label);
        if (name == currentLevel)
            label += " (open)";

        ImGui::PushID(name.c_str());
        const bool isChosen = name == m_chosenLevel;
        if (isChosen)
            Platform::PushChosenRow();
        if (ImGui::Selectable(label.c_str(), isChosen))
            m_chosenLevel = name;
        if (isChosen)
            Platform::PopChosenRow();
        ImGui::PopID();
    }

    void LevelsWindow::DrawButtons(const Gameplay::LevelCatalog& catalog, const std::string& currentLevel,
                                   std::optional<Request>& request)
    {
        using Kind = Request::Kind;

        ImGui::SeparatorText("Chosen level");
        const auto drawButton = [](const char* label, bool isEnabled)
        {
            ImGui::BeginDisabled(!isEnabled);
            const bool isPressed = ImGui::Button(label, ImVec2(-1.0f, 0.0f));
            ImGui::EndDisabled();

            return isPressed;
        };
        const auto change = [&](std::vector<std::string> campaign)
        { request = Request{.kind = Kind::ChangeCampaign, .name = {}, .title = {}, .campaign = std::move(campaign)}; };

        if (drawButton("Load", m_chosenLevel != currentLevel))
            request = Request{.kind = Kind::Load, .name = m_chosenLevel, .title = {}, .campaign = {}};
        if (drawButton("Rename", true))
            OpenDialog(Dialog::Rename, FindTitle(catalog, m_chosenLevel));
        if (drawButton("Delete", CanBeDeleted(catalog, m_chosenLevel)))
            request = Request{.kind = Kind::Delete, .name = m_chosenLevel, .title = {}, .campaign = {}};
        ImGui::SetItemTooltip("%s", m_chosenLevel == Gameplay::TestLevelName ? "The measurements need this level"
                                    : CanBeDeleted(catalog, m_chosenLevel)   ? "Asks before it does anything"
                                                                             : "The campaign needs at least one level");

        std::vector<std::string> campaign = catalog.campaign;
        const auto place = std::ranges::find(campaign, m_chosenLevel);
        if (place == campaign.end())
        {
            if (drawButton("Add to the campaign", true))
            {
                campaign.push_back(m_chosenLevel);
                change(std::move(campaign));
            }
            return;
        }

        const bool isFirst = place == campaign.begin();
        const bool isLast = place + 1 == campaign.end();
        if (drawButton("Move up", !isFirst))
        {
            std::iter_swap(place, place - 1);
            change(std::move(campaign));
        }
        else if (drawButton("Move down", !isLast))
        {
            std::iter_swap(place, place + 1);
            change(std::move(campaign));
        }
        else if (drawButton("Take out of the campaign", campaign.size() > 1))
        {
            campaign.erase(place);
            change(std::move(campaign));
        }
    }

    void LevelsWindow::OpenDialog(Dialog dialog, std::string_view title)
    {
        m_dialog = dialog;
        m_title.fill('\0');
        title.copy(m_title.data(), m_title.size() - 1);
    }

    void LevelsWindow::DrawDialog(std::optional<Request>& request)
    {
        if (m_dialog == Dialog::None)
            return;

        const bool isNew = m_dialog == Dialog::Create;
        const char* const name = isNew ? "New level" : "Rename level";
        const bool isJustOpened = !ImGui::IsPopupOpen(name);
        if (isJustOpened)
            ImGui::OpenPopup(name);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        if (!UI::BeginDialog(name,
                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
            return;

        ImGui::TextUnformatted(isNew ? "Name of the new level" : "New name of the level");
        if (isJustOpened)
            ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 20.0f);
        const bool isEnterPressed =
            ImGui::InputText("##Title", m_title.data(), m_title.size(), ImGuiInputTextFlags_EnterReturnsTrue);

        const bool isEmpty = m_title.front() == '\0';
        ImGui::BeginDisabled(isEmpty);
        const bool isAccepted = ImGui::Button(isNew ? "Create" : "Rename") || (isEnterPressed && !isEmpty);
        ImGui::EndDisabled();
        ImGui::SameLine();
        const bool isCanceled = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape);
        if (isAccepted)
            request = Request{.kind = isNew ? Request::Kind::Create : Request::Kind::Rename,
                              .name = isNew ? std::string() : m_chosenLevel,
                              .title = m_title.data(),
                              .campaign = {}};
        if (isAccepted || isCanceled)
        {
            m_dialog = Dialog::None;
            ImGui::CloseCurrentPopup();
        }
        UI::EndDialog();
    }
}
