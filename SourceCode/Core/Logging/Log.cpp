#include "Core/Logging/Log.h"

#include "Core/Logging/LogHistory.h"

#include <spdlog/logger.h>
#include <spdlog/sinks/base_sink.h>
#include <spdlog/sinks/msvc_sink.h>

#include <chrono>
#include <ctime>
#include <format>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

// spdlog is used only in this file. Its terms: messages are written to a logger, which passes them on to its sinks;
// a sink is a destination, such as a file.
namespace SmallCaliber::Core::Log
{
    namespace
    {
        // [12:03:41.512] [warning] [Platform] Message
        // %H:%M:%S.%e is the time with milliseconds, %l the level, %v the message. The category is a
        // part of the message, see WriteMessage().
        constexpr const char* MessagePattern = "[%H:%M:%S.%e] [%l] %v";

        // nullptr while logging is not running.
        std::unique_ptr<spdlog::logger> logger;

        // nullptr if nobody needs it, see LogSettings::history.
        LogHistory* logHistory = nullptr;

        // The same as at the beginning of MessagePattern.
        std::string FormatTime(std::chrono::system_clock::time_point time)
        {
            const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
            std::tm local{};
            localtime_s(&local, &seconds);
            const auto milliseconds =
                std::chrono::duration_cast<std::chrono::milliseconds>(time.time_since_epoch()).count() % 1000;

            return std::format("{:02}:{:02}:{:02}.{:03}", local.tm_hour, local.tm_min, local.tm_sec, milliseconds);
        }

        constexpr spdlog::level::level_enum ConvertToSPDLogLevel(LogLevel level) noexcept
        {
            switch (level)
            {
                case LogLevel::Trace:
                    return spdlog::level::trace;
                case LogLevel::Debug:
                    return spdlog::level::debug;
                case LogLevel::Info:
                    return spdlog::level::info;
                case LogLevel::Warning:
                    return spdlog::level::warn;
                case LogLevel::Error:
                    return spdlog::level::err;
                case LogLevel::Critical:
                    return spdlog::level::critical;
            }

            return spdlog::level::info;
        }

        // Writes messages to a file. The file sink of spdlog is not used because on Windows it opens the file by a name
        // in the code page of the system, which fails for a folder with other letters in its name (Cyrillic on an
        // English Windows). std::ofstream takes the path itself and opens any folder.
        // base_sink locks its mutex around the functions below, so they may be called from several threads.
        class FileSink final : public spdlog::sinks::base_sink<std::mutex>
        {
        public:
            explicit FileSink(const std::filesystem::path& path)
                : m_file(path, std::ios::binary | std::ios::trunc)
            {}

            [[nodiscard]] bool IsOpen() const
            {
                return m_file.is_open();
            }

        protected:
            void sink_it_(const spdlog::details::log_msg& message) override
            {
                // formatter_ belongs to base_sink. It applies MessagePattern and adds the end of the line.
                spdlog::memory_buf_t line;
                formatter_->format(message, line);
                m_file.write(line.data(), static_cast<std::streamsize>(line.size()));
            }

            void flush_() override
            {
                m_file.flush();
            }

        private:
            std::ofstream m_file;
        };
    }

    void Initialize(const LogSettings& settings)
    {
        Shutdown();

        // "_mt" means that the sink may be used from several threads.
        std::vector<spdlog::sink_ptr> sinks;

        // Does nothing when no debugger is attached.
        sinks.push_back(std::make_shared<spdlog::sinks::msvc_sink_mt>());

        const auto fileSink = std::make_shared<FileSink>(settings.filePath);
        if (fileSink->IsOpen())
            sinks.push_back(fileSink);

        logger = std::make_unique<spdlog::logger>("SmallCaliber", sinks.begin(), sinks.end());
        logger->set_pattern(MessagePattern);
        logger->set_level(ConvertToSPDLogLevel(settings.minimumLevel));

        // Written to the disk at once, so that the last messages survive a crash. The levels below may come every frame
        // and wait in memory, which is faster.
        logger->flush_on(spdlog::level::info);
        logHistory = settings.history;

        if (!fileSink->IsOpen())
            Write(LogCategory::Core, LogLevel::Warning, "The log file could not be opened, the game runs without it");
    }

    void Shutdown()
    {
        if (logger == nullptr)
            return;

        logger->flush();
        logger.reset();
        logHistory = nullptr;
    }
}

namespace SmallCaliber::Core::Log::Internal
{
    bool IsLevelEnabled(LogLevel level) noexcept
    {
        return logger != nullptr && logger->should_log(ConvertToSPDLogLevel(level));
    }

    void WriteMessage(LogCategory category, LogLevel level, std::string_view message)
    {
        if (logger == nullptr)
            return;

        // One time for all destinations, so that a line in the game is easy to find in the file.
        const auto time = std::chrono::system_clock::now();
        logger->log(time, spdlog::source_loc{}, ConvertToSPDLogLevel(level),
                    std::format("[{}] {}", LogCategoryNames[std::to_underlying(category)], message));

        if (logHistory != nullptr)
            logHistory->Add(
                LogEntry{.time = FormatTime(time), .level = level, .category = category, .message = std::string(message)});
    }
}
