#include "Editor/LevelHistory.h"

#include <gtest/gtest.h>

#include <string>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;
    using Gameplay::LevelItem;

    namespace
    {
        Level CreateLevel(std::string title)
        {
            Level level;
            level.title = std::move(title);

            return level;
        }

        const Selection First{LevelItem{LevelItem::Kind::Plant, 1}};
        const Selection Second{LevelItem{LevelItem::Kind::Prop, 2}};
    }

    TEST(LevelHistoryTests, UndoDoesNotBringBackOldTexts)
    {
        LevelHistory history;
        history.Start(CreateLevel("A"));
        history.Add(CreateLevel("B"), {}, {});
        static_cast<void>(history.TakeChange());

        const Gameplay::LevelTexts texts{{"Camp", "Reach the camp"}};
        history.ReplaceTexts(texts);
        EXPECT_TRUE(history.TakeChange());
        EXPECT_EQ(history.GetLevel().texts, texts);

        history.Undo();
        EXPECT_EQ(history.GetLevel().title, "A");
        EXPECT_EQ(history.GetLevel().texts, texts);
    }

    TEST(LevelHistoryTests, GoesBackAndForthTogetherWithTheSelection)
    {
        LevelHistory history;
        history.Start(CreateLevel("A"));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.TakeChange());

        history.Add(CreateLevel("B"), First, Second);
        history.Add(CreateLevel("C"), Second, {});
        EXPECT_TRUE(history.TakeChange());
        EXPECT_FALSE(history.TakeChange());
        EXPECT_FALSE(history.CanRedo());

        EXPECT_EQ(history.Undo(), Second);
        EXPECT_EQ(history.GetLevel().title, "B");
        EXPECT_EQ(history.Undo(), First);
        EXPECT_EQ(history.GetLevel().title, "A");
        EXPECT_FALSE(history.CanUndo());
        EXPECT_EQ(history.Redo(), Second);
        EXPECT_EQ(history.GetLevel().title, "B");
        EXPECT_TRUE(history.TakeChange());
    }

    TEST(LevelHistoryTests, NewChangeReplacesWhatWasUndone)
    {
        LevelHistory history;
        history.Start(CreateLevel("A"));
        history.Add(CreateLevel("B"), {}, {});
        history.Undo();

        history.Add(CreateLevel("C"), {}, {});

        EXPECT_FALSE(history.CanRedo());
        history.Undo();
        EXPECT_EQ(history.GetLevel().title, "A");
    }

    TEST(LevelHistoryTests, ForgetsTheOldestStates)
    {
        LevelHistory history;
        history.Start(CreateLevel("Start"));
        for (int number = 0; number < 600; ++number)
            history.Add(CreateLevel(std::to_string(number)), {}, {});

        while (history.CanUndo())
            history.Undo();

        EXPECT_EQ(history.GetLevel().title, "100");
    }
}
