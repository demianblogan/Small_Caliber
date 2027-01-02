#include "Application/MeasuringRun.h"

#include "Core/Files/TextFile.h"
#include "Core/Logging/Log.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <format>
#include <string_view>
#include <utility>

namespace SmallCaliber
{
    using namespace Core;

    namespace
    {
        constexpr int DrivingEnd = MeasuringRun::WarmUpTicks + MeasuringRun::MeasuredTicks;

        struct RoutePart
        {
            int endTick;
            glm::vec2 direction; // On the screen, see Input::TankControls
        };

        // Past a block of the test ground up to the tape at the edge, where the camera stops, and then along the tape.
        constexpr std::array Route{
            RoutePart{MeasuringRun::WarmUpTicks, {0.0f, 0.0f}},
            RoutePart{MeasuringRun::WarmUpTicks + 40, {-0.7071f, 0.7071f}},
            RoutePart{MeasuringRun::WarmUpTicks + 215, {0.0f, 1.0f}},
            RoutePart{DrivingEnd, {-1.0f, 0.0f}},
        };

        struct Picture
        {
            int tick;
            std::string_view name;
        };

        // The last two show neighboring frames. Where they differ, the picture shakes or flickers.
        constexpr std::array Pictures{
            Picture{MeasuringRun::StartPictureTick, "start"},
            Picture{DrivingEnd, "driving"},
            Picture{DrivingEnd + MeasuringRun::StoppingTicks, "standing"},
            Picture{DrivingEnd + MeasuringRun::StoppingTicks, "standing, next frame"},
        };
    }

    std::vector<MeasuringStep> CreateMeasuringSteps()
    {
        std::vector<MeasuringStep> steps{
            MeasuringStep{.name = "Off", .antiAliasing = Renderer::AntiAliasing::Off},
            MeasuringStep{.name = "TAA", .antiAliasing = Renderer::AntiAliasing::TAA},
        };

        for (std::size_t index = 0; index < Renderer::FSRPresetNames.size(); ++index)
        {
            const auto preset = static_cast<Renderer::FSRPreset>(index);
            steps.push_back(MeasuringStep{
                .name = std::format("FSR {} ({}%)", Renderer::FSRPresetNames[index], Renderer::CalculateScenePercent(preset)),
                .antiAliasing = Renderer::AntiAliasing::FSR,
                .FSRQuality = preset,
            });
        }

        for (const Renderer::DLSSModel model : {Renderer::DLSSModel::Convolutional, Renderer::DLSSModel::Transformer})
            for (std::size_t index = 0; index < Renderer::DLSSPresetNames.size(); ++index)
            {
                const auto preset = static_cast<Renderer::DLSSPreset>(index);
                steps.push_back(MeasuringStep{
                    .name =
                        std::format("DLSS {} ({}%), {}", Renderer::DLSSPresetNames[index], Renderer::GetScenePercent(preset),
                                    Renderer::DLSSModelNames[static_cast<std::size_t>(model)]),
                    .antiAliasing = Renderer::AntiAliasing::DLSS,
                    .DLSSQuality = preset,
                    .DLSSNetwork = model,
                });
            }

        return steps;
    }

    std::expected<std::vector<MeasuringStep>, std::string> ChooseMeasuringSteps(std::vector<MeasuringStep> steps,
                                                                                std::string_view name)
    {
        std::string names;
        for (const MeasuringStep& step : steps)
            names += std::format("\n{}", step.name);

        std::erase_if(steps, [name](const MeasuringStep& step) { return !step.name.starts_with(name); });
        if (steps.empty())
            return std::unexpected(std::format("No mode begins with \"{}\". The modes:{}", name, names));

        return steps;
    }

    glm::vec2 FindWayToMiddle(glm::vec2 playerPlace)
    {
        // Up on the screen is -Z. Who starts in the middle drives up.
        const float distance = glm::length(playerPlace);

        return distance > 1.0f ? glm::vec2(-playerPlace.x, playerPlace.y) / distance : glm::vec2(0.0f, 1.0f);
    }

    MeasuringRun::MeasuringRun(std::filesystem::path directory, MeasuredComputer computer, MeasuredLevel level,
                               std::vector<MeasuringStep> steps)
        : m_directory(std::move(directory))
        , m_computer(std::move(computer))
        , m_level(std::move(level))
        , m_steps(std::move(steps))
    {}

    bool MeasuringRun::IsFinished() const noexcept
    {
        return m_stepIndex == m_steps.size();
    }

    const MeasuringStep& MeasuringRun::GetStep() const
    {
        assert(!IsFinished());

        return m_steps[m_stepIndex];
    }

    bool MeasuringRun::TakeStepStart() noexcept
    {
        return std::exchange(m_isStepNew, false);
    }

    Input::TankControls MeasuringRun::GetControls() const
    {
        // The barrel turns once in four seconds and stops together with the tank.
        const float angle = glm::radians(static_cast<float>(std::min(m_tick, DrivingEnd)) * 1.5f);
        Input::TankControls controls{.aimDirection = glm::vec2(glm::sin(angle), glm::cos(angle)),
                                     .isFiring = m_level.isShooting && m_tick < DrivingEnd};

        if (m_level.wayToMiddle.has_value())
        {
            if (m_tick >= WarmUpTicks && m_tick < DrivingEnd)
                controls.moveDirection = *m_level.wayToMiddle;

            return controls;
        }

        const auto part =
            std::ranges::find_if(Route, [this](const RoutePart& candidate) { return m_tick < candidate.endTick; });
        if (part != Route.end())
            controls.moveDirection = part->direction;

        return controls;
    }

    bool MeasuringRun::IsEnemyExploding() const noexcept
    {
        constexpr int TicksBetween = 60;

        return m_level.isBattle && m_tick < DrivingEnd && m_tick % TicksBetween == TicksBetween / 2;
    }

    const MeasuredLevel& MeasuringRun::GetLevel() const noexcept
    {
        return m_level;
    }

    void MeasuringRun::FinishTick() noexcept
    {
        ++m_tick;
    }

    std::optional<std::filesystem::path> MeasuringRun::TakePicturePath()
    {
        const auto index = static_cast<std::size_t>(m_pictureCount);
        if (index == Pictures.size() || m_tick < Pictures[index].tick)
            return std::nullopt;

        ++m_pictureCount;

        return m_directory / std::format("{:02} {} {}.png", m_stepIndex + 1, GetStep().name, Pictures[index].name);
    }

    void MeasuringRun::FinishFrame(const FrameResult& result)
    {
        if (!result.isModeAvailable)
        {
            FinishStep(false);
            return;
        }

        if (m_tick >= WarmUpTicks && m_tick < DrivingEnd)
        {
            m_measurements.Add(result.measurement, result.passes);
            m_mode.usedVideoMemory = result.usedVideoMemory;
            m_mode.pictureSize = result.pictureSize;
            m_mode.wasFocusLost = m_mode.wasFocusLost || !result.isFocused;
        }

        if (static_cast<std::size_t>(m_pictureCount) == Pictures.size())
            FinishStep(true);
    }

    void MeasuringRun::FinishStep(bool isModeAvailable)
    {
        m_mode.name = GetStep().name;
        if (isModeAvailable)
            m_mode.summary = m_measurements.Summarize();
        m_results.push_back(std::exchange(m_mode, MeasuredMode{}));

        m_measurements = FrameMeasurements{};
        m_tick = 0;
        m_pictureCount = 0;
        m_isStepNew = true;
        ++m_stepIndex;

        WriteReport();
    }

    void MeasuringRun::WriteReport() const
    {
        const std::string report = CreateMeasurementReport(m_computer, m_level.name, m_results, IsFinished());
        if (const auto written = WriteTextFile(m_directory / "Report.txt", report); !written.has_value())
            Log::Write(LogCategory::Core, LogLevel::Error, "{}", written.error());
    }
}
