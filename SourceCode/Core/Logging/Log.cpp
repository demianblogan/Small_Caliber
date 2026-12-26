#include "Core/Logging/Log.h"

#include <spdlog/logger.h>
#include <spdlog/sinks/base_sink.h>
#include <spdlog/sinks/msvc_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// spdlog is used only in this file. Its terms: messages are written to a logger, which passes them on to its sinks;
// a sink is a destination, such as a file or the console.
namespace SmallCaliber::Core::Log
{
    namespace
    {
        // [12:03:41.512] [warning] [Platform] Message
        // %H:%M:%S.%e is the time with milliseconds, %l the level, %v the message. The console colors what stands
        // between %^ and %$. The category is a part of the message, see WriteMessage().
        constexpr const char* MessagePattern = "[%H:%M:%S.%e] [%^%l%$] %v";

        // nullptr while logging is not running.
        std::unique_ptr<spdlog::logger> logger;

        constexpr std::string_view ConvertToString(LogCategory category) noexcept
        {
            switch (category)
            {
                case LogCategory::Core:
                    return "Core";
                case LogCategory::Gameplay:
                    return "Gameplay";
                case LogCategory::Input:
                    return "Input";
                case LogCategory::Platform:
                    return "Platform";
                case LogCategory::Renderer:
                    return "Renderer";
                case LogCategory::UI:
                    return "UI";
            }

            return "Unknown";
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

        if (settings.isConsoleEnabled)
            sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());

        const auto fileSink = std::make_shared<FileSink>(settings.filePath);
        if (fileSink->IsOpen())
            sinks.push_back(fileSink);

        logger = std::make_unique<spdlog::logger>("SmallCaliber", sinks.begin(), sinks.end());
        logger->set_pattern(MessagePattern);
        logger->set_level(ConvertToSPDLogLevel(settings.minimumLevel));

        // Written to the disk at once, so that the last messages survive a crash. The levels below may come every frame
        // and wait in memory, which is faster.
        logger->flush_on(spdlog::level::info);

        if (!fileSink->IsOpen())
            Write(LogCategory::Core, LogLevel::Warning, "The log file could not be opened, the game runs without it");
    }

    void Shutdown()
    {
        if (logger == nullptr)
            return;

        logger->flush();
        logger.reset();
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
        if (logger != nullptr)
            logger->log(ConvertToSPDLogLevel(level), "[{}] {}", ConvertToString(category), message);
    }
}
