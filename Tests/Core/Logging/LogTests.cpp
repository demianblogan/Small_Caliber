#include "Core/Logging/Log.h"
#include "Core/Logging/LogHistory.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

namespace SmallCaliber::Core
{
    namespace
    {
        std::string ReadFile(const std::filesystem::path& path)
        {
            std::ifstream file(path, std::ios::binary);

            return std::string(std::istreambuf_iterator<char>(file), {});
        }
    }

    // Every test writes into its own folder, which is removed afterwards. The Cyrillic name checks that the log works in
    // any folder, whatever the language of Windows is.
    class LogTest : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            const std::string testName = ::testing::UnitTest::GetInstance()->current_test_info()->name();
            m_directory = std::filesystem::temp_directory_path() / u8"SmallCaliberЖурнал";
            m_directory += testName;
            m_filePath = m_directory / "Test.log";
            std::filesystem::create_directories(m_directory);
        }

        void TearDown() override
        {
            Log::Shutdown();
            std::filesystem::remove_all(m_directory);
        }

        void InitializeLog(LogLevel minimumLevel)
        {
            Log::Initialize(LogSettings{.filePath = m_filePath, .minimumLevel = minimumLevel, .history = &m_history});
        }

        std::filesystem::path m_directory;
        std::filesystem::path m_filePath;
        LogHistory m_history;
    };

    TEST_F(LogTest, WritesLevelCategoryAndFormattedMessage)
    {
        InitializeLog(LogLevel::Trace);
        Log::Write(LogCategory::Platform, LogLevel::Warning, "Window {}x{}", 1280, 720);
        Log::Shutdown();

        EXPECT_TRUE(ReadFile(m_filePath).contains("[warning] [Platform] Window 1280x720"));
    }

    TEST_F(LogTest, SkipsMessagesBelowMinimumLevel)
    {
        InitializeLog(LogLevel::Info);
        Log::Write(LogCategory::Core, LogLevel::Debug, "Hidden");
        Log::Write(LogCategory::Core, LogLevel::Info, "Visible");
        Log::Shutdown();

        const std::string text = ReadFile(m_filePath);
        EXPECT_FALSE(text.contains("Hidden"));
        EXPECT_TRUE(text.contains("Visible"));
    }

    TEST_F(LogTest, HistoryHasTheLinesOfTheFile)
    {
        InitializeLog(LogLevel::Info);
        Log::Write(LogCategory::UI, LogLevel::Debug, "Hidden");
        Log::Write(LogCategory::Renderer, LogLevel::Error, "Device {}", "lost");
        Log::Shutdown();
        Log::Write(LogCategory::UI, LogLevel::Error, "Too late");

        const std::string text = ReadFile(m_filePath);
        m_history.Read(
            [&text](const std::deque<LogEntry>& entries)
            {
                ASSERT_EQ(entries.size(), 1);
                EXPECT_EQ(entries[0].category, LogCategory::Renderer);
                EXPECT_EQ(entries[0].level, LogLevel::Error);
                EXPECT_TRUE(text.contains(std::format("[{}] [error] [Renderer] Device lost", entries[0].time)));
            });
    }

    // A message must be in the file before the log is closed: after a crash nobody closes it.
    TEST_F(LogTest, WritesInfoToFileAtOnce)
    {
        InitializeLog(LogLevel::Info);
        Log::Write(LogCategory::Core, LogLevel::Info, "Before a crash");

        EXPECT_TRUE(ReadFile(m_filePath).contains("Before a crash"));
    }

    TEST_F(LogTest, IgnoresMessagesAfterShutdown)
    {
        InitializeLog(LogLevel::Trace);
        Log::Shutdown();
        Log::Write(LogCategory::Core, LogLevel::Critical, "Too late");

        EXPECT_TRUE(ReadFile(m_filePath).empty());
    }

    TEST_F(LogTest, StartsWithEmptyFile)
    {
        InitializeLog(LogLevel::Info);
        Log::Write(LogCategory::Core, LogLevel::Info, "First run");
        InitializeLog(LogLevel::Info);
        Log::Write(LogCategory::Core, LogLevel::Info, "Second run");
        Log::Shutdown();

        const std::string text = ReadFile(m_filePath);
        EXPECT_FALSE(text.contains("First run"));
        EXPECT_TRUE(text.contains("Second run"));
    }

    TEST_F(LogTest, KeepsRunningWithoutFile)
    {
        // A folder cannot be opened as a file.
        Log::Initialize(LogSettings{.filePath = m_directory});

        EXPECT_NO_THROW(Log::Write(LogCategory::Core, LogLevel::Info, "No file"));
    }

    TEST_F(LogTest, KeepsLinesWholeWhenThreadsWriteTogether)
    {
        constexpr int ThreadCount = 4;
        constexpr int MessageCount = 200;

        InitializeLog(LogLevel::Debug);
        {
            std::vector<std::jthread> threads;
            for (int thread = 0; thread < ThreadCount; ++thread)
            {
                threads.emplace_back(
                    [thread]
                    {
                        for (int message = 0; message < MessageCount; ++message)
                            Log::Write(LogCategory::Core, LogLevel::Debug, "<{}:{}>", thread, message);
                    });
            }
        } // The threads are joined here
        Log::Shutdown();

        const std::string text = ReadFile(m_filePath);
        for (int thread = 0; thread < ThreadCount; ++thread)
            for (int message = 0; message < MessageCount; ++message)
                EXPECT_TRUE(text.contains(std::format("[debug] [Core] <{}:{}>", thread, message)));
    }
}
