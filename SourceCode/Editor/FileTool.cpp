#include "Editor/FileTool.h"

#include "Core/Logging/Log.h"
#include "Editor/LevelFiles.h"
#include "Gameplay/LevelFile.h"
#include "Input/Key.h"
#include "Platform/RecycleBin.h"
#include "UI/Windows.h"

#include <imgui.h>

#include <algorithm>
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
        m_newTexts.reset();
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
        else if (m_secondsSinceLook >= SecondsBetweenLooks && !FindOutsideChange())
            FindNewTexts();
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

    std::optional<Gameplay::LevelTexts> FileTool::TakeNewTexts() noexcept
    {
        return std::exchange(m_newTexts, std::nullopt);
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
        if (ImGui::Button("Save level"))
            Save(level);
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("Ctrl+S");
        ImGui::SameLine();
        ImGui::BeginDisabled(isToolBusy);
        if (ImGui::Button("Level list"))
        {
            m_levelsWindow.Toggle();
            m_isCatalogChanged = m_levelsWindow.IsVisible(); // Somebody may have added a level
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s%s", level.title.c_str(), IsLevelChanged() ? " (not saved)" : "");
    }

    void FileTool::Draw(const Gameplay::LevelCatalog& catalog, const Level& level)
    {
        if (std::optional<LevelsWindow::Request> request = m_levelsWindow.Draw(catalog, GetLocation().name);
            request.has_value() && !IsAsking())
            Do(std::move(*request), level);

        if (IsAsking())
            DrawQuestion(catalog, level);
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

    void FileTool::FindNewTexts()
    {
        std::expected<std::optional<Gameplay::LevelTexts>, std::string> texts = m_document.LoadNewTexts();
        if (texts.has_value())
            m_newTexts = std::move(*texts);
        else
            ReportMistake(
                std::format("The new texts of the level are not used, because their file has a mistake.\n{}", texts.error()));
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

    void FileTool::Do(LevelsWindow::Request request, const Level& level)
    {
        using Kind = LevelsWindow::Request::Kind;

        const std::filesystem::path& directory = GetLocation().directory;
        if (request.kind == Kind::Load)
        {
            RequestLevel(std::move(request.name));
            return;
        }

        if (request.kind == Kind::Delete)
        {
            m_unwantedLevel = std::move(request.name);
            m_question = Question::DeleteLevel;
            return;
        }

        if (request.kind == Kind::Rename && request.name == GetLocation().name)
        {
            // It may have other changes that are not saved yet, so this is one more of them, which can be undone.
            m_newLevel = level;
            m_newLevel->title = std::move(request.title);
            return;
        }

        std::expected<void, std::string> result;
        if (request.kind == Kind::Create)
            request.name = FindFolderName(directory, request.title);
        if (request.kind == Kind::ChangeCampaign)
            result = Gameplay::SaveCampaign(directory, request.campaign);
        else if (request.kind == Kind::Rename)
            result = ChangeTitle(directory, request.name, std::move(request.title));
        else
            result = Gameplay::SaveLevel(Gameplay::GetLevelPath(directory, request.name), CreateNewLevel(request.title));

        m_isCatalogChanged = true;
        if (!result.has_value())
            ReportMistake(std::move(result.error()));
        else if (request.kind == Kind::Create)
            RequestLevel(std::move(request.name));
    }

    void FileTool::Delete(const Gameplay::LevelCatalog& catalog)
    {
        const LevelLocation& location = GetLocation();
        m_isCatalogChanged = true;
        if (const auto deleted = DeleteLevel(location.directory, catalog, m_unwantedLevel, Platform::MoveToRecycleBin);
            !deleted.has_value())
        {
            ReportMistake(deleted.error());
            return;
        }

        Log::Write(LogCategory::Gameplay, LogLevel::Info, "The level {} was deleted", m_unwantedLevel);
        if (m_unwantedLevel != location.name)
        {
            // Otherwise a new level with this name would get the old changes.
            LevelDocument::RemoveAutosave(LevelLocation{
                .directory = location.directory, .autosaveDirectory = location.autosaveDirectory, .name = m_unwantedLevel});
            return;
        }

        const auto isOther = [this](const std::string& name) { return name != m_unwantedLevel; };
        m_isAutosaveUnwanted = true;
        m_chosenLevel = *std::ranges::find_if(catalog.campaign, isOther); // CanBeDeleted() has looked that there is one
    }

    void FileTool::DrawQuestion(const Gameplay::LevelCatalog& catalog, const Level& level)
    {
        constexpr const char* Title = "Level editor";

        if (!ImGui::IsPopupOpen(Title))
            ImGui::OpenPopup(Title);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        if (!UI::BeginDialog(Title,
                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
            return;

        // The answer may lead to the next question, which is shown in the next frame.
        const Question question = std::exchange(m_question, Question::None);
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
        bool isAnswered = true;
        switch (question)
        {
            case Question::None:
                break;

            case Question::SaveBeforeLeaving:
                ImGui::Text("The level \"%s\" has changes that are not saved.", level.title.c_str());
                ImGui::Spacing();
                if (ImGui::Button("Save"))
                {
                    if (Save(level))
                        m_chosenLevel = std::move(m_requestedLevel);
                }
                else if (ImGui::SameLine(); ImGui::Button("Do not save"))
                {
                    m_isAutosaveUnwanted = true;
                    m_chosenLevel = std::move(m_requestedLevel);
                }
                else if (ImGui::SameLine(); !ImGui::Button("Cancel"))
                    isAnswered = false;
                break;

            case Question::RestoreAutosave:
                ImGui::Text("Last time the level \"%s\" had changes that were not saved.", level.title.c_str());
                ImGui::Spacing();
                if (ImGui::Button("Restore them"))
                    m_newLevel = std::exchange(m_offeredLevel, std::nullopt);
                else if (ImGui::SameLine(); ImGui::Button("Delete them"))
                    m_document.RemoveAutosave();
                else
                    isAnswered = false;
                break;

            case Question::LoadOutsideChange:
                ImGui::Text("Another program has changed the file of the level \"%s\".", level.title.c_str());
                ImGui::Spacing();
                if (ImGui::Button("Load the file"))
                    m_newLevel = std::exchange(m_offeredLevel, std::nullopt);
                else if (ImGui::SameLine(); ImGui::Button("Keep the level of the editor"))
                    KeepChange(level);
                else
                    isAnswered = false;
                ImGui::TextDisabled("After loading, Undo brings the level of the editor back.");
                break;

            case Question::DeleteLevel:
            {
                const auto title = catalog.titles.find(m_unwantedLevel);
                ImGui::Text("Delete the level \"%s\"?",
                            title != catalog.titles.end() ? title->second.c_str() : m_unwantedLevel.c_str());
                ImGui::TextDisabled("Its folder %s goes to the recycle bin of Windows. Undo does not bring it back.",
                                    m_unwantedLevel.c_str());
                ImGui::Spacing();
                if (ImGui::Button("Delete"))
                    Delete(catalog);
                else if (ImGui::SameLine(); !ImGui::Button("Cancel"))
                    isAnswered = false;
                break;
            }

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
        UI::EndDialog();
    }

    void FileTool::ReportMistake(std::string message)
    {
        Log::Write(LogCategory::Gameplay, LogLevel::Error, "{}", message);
        m_mistake = std::move(message);
        m_question = Question::Mistake;
    }
}
