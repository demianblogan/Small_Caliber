#include "Editor/FileTool.h"

#include "Core/Logging/Log.h"
#include "Editor/LevelFiles.h"
#include "Gameplay/LevelFile.h"
#include "Input/Key.h"

#include <imgui.h>

#include <expected>
#include <format>
#include <utility>

namespace SmallCaliber::Editor
{
    using namespace Core;
    using Gameplay::Level;

    void FileTool::Open(LevelLocation location, const Level& level)
    {
        // Only now, because the other level could not be loaded if there is a mistake in its file.
        if (m_isAutosaveUnwanted)
            m_document.RemoveAutosave();
        m_isAutosaveUnwanted = false;

        m_document.Open(std::move(location), level);
        m_question = Question::None;
        m_offeredLevel.reset();
        m_newLevel.reset();
        m_secondsSinceLook = 0.0f;

        std::expected<std::optional<Level>, std::string> autosave = m_document.LoadAutosave();
        if (!autosave.has_value())
            Log::Write(LogCategory::Gameplay, LogLevel::Warning, "The changes from last time are lost: {}", autosave.error());
        else if (autosave->has_value())
        {
            m_offeredLevel = std::move(*autosave);
            m_question = Question::RestoreAutosave;
        }
    }

    const LevelLocation& FileTool::GetLocation() const noexcept
    {
        return m_document.GetLocation();
    }

    bool FileTool::IsLevelChanged() const noexcept
    {
        return m_document.IsChanged();
    }

    void FileTool::KeepChange(const Level& level)
    {
        m_isAutosaveUnwanted = false;
        if (const auto updated = m_document.Update(level); !updated.has_value())
            Log::Write(LogCategory::Gameplay, LogLevel::Warning, "The changes are not kept: {}", updated.error());
    }

    void FileTool::Update(const Input::InputDevices& devices, float seconds, const Level& level, bool isToolBusy)
    {
        using Input::Key;

        constexpr float SecondsBetweenLooks = 1.0f;

        // Always, so that a key that is held during a question does not count afterwards.
        const bool isControlHeld =
            devices.keyboard.IsKeyHeld(Key::LeftControl) || devices.keyboard.IsKeyHeld(Key::RightControl);
        const bool isSavePressed = m_savePress.Update(devices.keyboard.IsKeyHeld(Key::S)) && isControlHeld;
        m_secondsSinceLook += seconds;
        if (isToolBusy || IsAsking())
            return;

        if (isSavePressed && IsLevelChanged())
            Save(level);
        else if (m_secondsSinceLook >= SecondsBetweenLooks)
            FindOutsideChange();
    }

    void FileTool::RequestLevel(std::string name)
    {
        m_isAutosaveUnwanted = false;
        if (!IsLevelChanged())
        {
            m_chosenLevel = std::move(name);
            return;
        }

        m_requestedLevel = std::move(name);
        m_question = Question::SaveBeforeLeaving;
    }

    std::optional<std::string> FileTool::TakeChosenLevel() noexcept
    {
        return std::exchange(m_chosenLevel, std::nullopt);
    }

    std::optional<Level> FileTool::TakeNewLevel() noexcept
    {
        return std::exchange(m_newLevel, std::nullopt);
    }

    bool FileTool::TakeCatalogChange() noexcept
    {
        return std::exchange(m_isCatalogChanged, false);
    }

    bool FileTool::IsAsking() const noexcept
    {
        return m_question != Question::None;
    }

    void FileTool::DrawInBar(const Level& level, bool isToolBusy)
    {
        ImGui::BeginDisabled(!IsLevelChanged() || isToolBusy);
        if (ImGui::Button("Save"))
            Save(level);
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("Ctrl+S");
        ImGui::SameLine();
        ImGui::BeginDisabled(isToolBusy);
        if (ImGui::Button("Levels"))
        {
            m_levelsWindow.Toggle();
            m_isCatalogChanged = m_levelsWindow.IsVisible(); // Somebody may have added a level
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s%s", GetLocation().name.c_str(), IsLevelChanged() ? " (not saved)" : "");
    }

    void FileTool::Draw(const Gameplay::LevelCatalog& catalog, const Level& level)
    {
        if (std::optional<LevelsWindow::Request> request = m_levelsWindow.Draw(catalog, GetLocation().name);
            request.has_value() && !IsAsking())
            Do(std::move(*request), catalog, level);

        if (IsAsking())
            DrawQuestion(level);
    }

    bool FileTool::Save(const Level& level)
    {
        // Otherwise the work of the other program would be gone.
        if (FindOutsideChange())
            return false;

        if (const auto saved = m_document.Save(level); !saved.has_value())
        {
            ReportMistake(saved.error());
            return false;
        }

        Log::Write(LogCategory::Gameplay, LogLevel::Info, "The level {} was saved", GetLocation().name);

        return true;
    }

    bool FileTool::FindOutsideChange()
    {
        m_secondsSinceLook = 0.0f;
        std::expected<std::optional<Level>, std::string> change = m_document.LoadOutsideChange();
        if (!change.has_value())
        {
            ReportMistake(std::format("Another program has changed the file of the level, but it has a mistake.\n{}\n\n"
                                      "Saving the level replaces the file.",
                                      change.error()));
            return true;
        }
        if (!change->has_value())
            return false;

        m_offeredLevel = std::move(*change);
        m_question = Question::LoadOutsideChange;

        return true;
    }

    void FileTool::Do(LevelsWindow::Request request, const Gameplay::LevelCatalog& catalog, const Level& level)
    {
        using Kind = LevelsWindow::Request::Kind;

        const std::filesystem::path& directory = GetLocation().directory;
        if (request.kind == Kind::Open)
        {
            RequestLevel(std::move(request.name));
            return;
        }

        std::expected<void, std::string> result;
        if (request.kind == Kind::ChangeCampaign)
            result = Gameplay::SaveCampaign(directory, request.campaign);
        else if (request.kind == Kind::Rename)
            result = RenameLevel(directory, catalog.campaign, GetLocation().name, request.name)
                         .and_then([&] { return m_document.Rename(request.name, level); });
        else
            result = CheckNewLevelName(directory, request.name)
                         .and_then(
                             [&]
                             {
                                 return Gameplay::SaveLevel(Gameplay::GetLevelPath(directory, request.name),
                                                            request.kind == Kind::Copy ? level : CreateNewLevel(request.name));
                             });

        m_isCatalogChanged = true;
        if (!result.has_value())
            ReportMistake(std::move(result.error()));
        else if (request.kind == Kind::Create)
            RequestLevel(std::move(request.name));
        else if (request.kind == Kind::Copy)
        {
            // The changes belong to the copy now, and the first level is as in its file.
            m_document.RemoveAutosave();
            LevelLocation location = GetLocation();
            location.name = std::move(request.name);
            m_document.Open(std::move(location), level);
        }
    }

    void FileTool::DrawQuestion(const Level& level)
    {
        constexpr const char* Title = "Level Editor";

        if (!ImGui::IsPopupOpen(Title))
            ImGui::OpenPopup(Title);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        if (!ImGui::BeginPopupModal(Title, nullptr,
                                    ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                                        ImGuiWindowFlags_NoSavedSettings))
            return;

        // The answer may lead to the next question, which is shown in the next frame.
        const Question question = std::exchange(m_question, Question::None);
        const std::string& name = GetLocation().name;
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
        bool isAnswered = true;
        switch (question)
        {
            case Question::None:
                break;

            case Question::SaveBeforeLeaving:
                ImGui::Text("The level %s has changes that are not saved.", name.c_str());
                ImGui::Spacing();
                if (ImGui::Button("Save"))
                {
                    if (Save(level))
                        m_chosenLevel = std::move(m_requestedLevel);
                }
                else if (ImGui::SameLine(); ImGui::Button("Do Not Save"))
                {
                    m_isAutosaveUnwanted = true;
                    m_chosenLevel = std::move(m_requestedLevel);
                }
                else if (ImGui::SameLine(); !ImGui::Button("Cancel"))
                    isAnswered = false;
                break;

            case Question::RestoreAutosave:
                ImGui::Text("Last time the level %s had changes that were not saved.", name.c_str());
                ImGui::Spacing();
                if (ImGui::Button("Restore Them"))
                    m_newLevel = std::exchange(m_offeredLevel, std::nullopt);
                else if (ImGui::SameLine(); ImGui::Button("Delete Them"))
                    m_document.RemoveAutosave();
                else
                    isAnswered = false;
                break;

            case Question::LoadOutsideChange:
                ImGui::Text("Another program has changed the file of the level %s.", name.c_str());
                ImGui::Spacing();
                if (ImGui::Button("Load the File"))
                    m_newLevel = std::exchange(m_offeredLevel, std::nullopt);
                else if (ImGui::SameLine(); ImGui::Button("Keep the Level of the Editor"))
                    KeepChange(level);
                else
                    isAnswered = false;
                ImGui::TextDisabled("After loading, Undo brings the level of the editor back.");
                break;

            case Question::Mistake:
                ImGui::TextUnformatted(m_mistake.c_str());
                ImGui::Spacing();
                isAnswered = ImGui::Button("OK");
                break;
        }
        ImGui::PopTextWrapPos();

        if (!isAnswered)
            m_question = question;
        else
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    void FileTool::ReportMistake(std::string message)
    {
        Log::Write(LogCategory::Gameplay, LogLevel::Error, "{}", message);
        m_mistake = std::move(message);
        m_question = Question::Mistake;
    }
}
