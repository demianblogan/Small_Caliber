#pragma once

#include "Editor/LevelDocument.h"
#include "Editor/LevelsWindow.h"
#include "Gameplay/Level.h"
#include "Gameplay/LevelCatalog.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"

#include <optional>
#include <string>

namespace SmallCaliber::Editor
{
    // Everything between the editor and the files of the levels: saves the level, shows the list of all levels, and asks
    // before anything is lost.
    class FileTool
    {
    public:
        // The level was loaded. Asks if there are changes of it from an earlier run that were never saved.
        void Open(LevelLocation location, const Gameplay::Level& level);

        [[nodiscard]] const LevelLocation& GetLocation() const noexcept;

        // The level is not as in its file.
        [[nodiscard]] bool IsLevelChanged() const noexcept;

        // Called after every change of the level.
        void KeepChange(const Gameplay::Level& level);

        // Called once per frame. Ctrl+S saves the level; also looks from time to time if another program has changed the file.
        // Neither happens while a tool is in the middle of a change.
        void Update(const Input::InputDevices& devices, float seconds, const Gameplay::Level& level, bool isToolBusy);

        // The designer wants to go to another level or to read this one again. Asks first if there are changes.
        void RequestLevel(std::string name);

        // The level to load, once after all questions are answered.
        [[nodiscard]] std::optional<std::string> TakeChosenLevel() noexcept;

        // What has to take the place of the level, as a change that can be undone.
        [[nodiscard]] std::optional<Gameplay::Level> TakeNewLevel() noexcept;

        // Once after another program has written the texts of the level.
        [[nodiscard]] std::optional<Gameplay::LevelTexts> TakeNewTexts() noexcept;

        // True once after the list of the levels has to be read again.
        [[nodiscard]] bool TakeCatalogChange() noexcept;

        // A question is on the screen. Nothing else can be done until it is answered.
        [[nodiscard]] bool IsAsking() const noexcept;

        // The buttons and the title of the level, called inside of the bar of the editor.
        void DrawInBar(const Gameplay::Level& level, bool isToolBusy);

        // The list of the levels and the question.
        void Draw(const Gameplay::LevelCatalog& catalog, const Gameplay::Level& level);

    private:
        enum class Question
        {
            None,
            SaveBeforeLeaving,
            RestoreAutosave,
            LoadOutsideChange,
            DeleteLevel,
            Mistake, // Only says what has not worked
        };

        // Returns false if it has not worked, or if there is a question first.
        bool Save(const Gameplay::Level& level);

        void FindNewTexts();

        // Returns true if another program has changed the file and there is a question about it now.
        bool FindOutsideChange();

        void Do(LevelsWindow::Request request, const Gameplay::Level& level);

        // The open level is left for the first one that stays.
        void Delete(const Gameplay::LevelCatalog& catalog);
        void DrawQuestion(const Gameplay::LevelCatalog& catalog, const Gameplay::Level& level);
        void ReportMistake(std::string message);

        LevelDocument m_document;
        LevelsWindow m_levelsWindow;

        Question m_question = Question::None;
        std::string m_mistake;
        std::string m_requestedLevel;                  // For SaveBeforeLeaving
        std::string m_unwantedLevel;                   // For DeleteLevel
        std::optional<Gameplay::Level> m_offeredLevel; // For RestoreAutosave and LoadOutsideChange

        std::optional<std::string> m_chosenLevel;
        std::optional<Gameplay::Level> m_newLevel;
        std::optional<Gameplay::LevelTexts> m_newTexts;
        bool m_isCatalogChanged = false;
        bool m_isAutosaveUnwanted = false; // The designer leaves the level without its changes

        float m_secondsSinceLook = 0.0f;
        Input::PressDetector m_savePress;
    };
}
