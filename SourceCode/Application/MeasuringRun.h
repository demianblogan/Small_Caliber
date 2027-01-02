#pragma once

#include "Application/FrameMeasurements.h"
#include "Application/MeasurementReport.h"
#include "Input/TankControls.h"
#include "Renderer/AntiAliasing.h"
#include "Renderer/DLSSPreset.h"
#include "Renderer/FSRPreset.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber
{
    // One way to draw the game that is measured.
    struct MeasuringStep
    {
        std::string name;
        Renderer::AntiAliasing antiAliasing = Renderer::AntiAliasing::Off;
        Renderer::FSRPreset FSRQuality = Renderer::FSRPreset::NativeAA;
        Renderer::DLSSPreset DLSSQuality = Renderer::DLSSPreset::DLAA;
        Renderer::DLSSModel DLSSNetwork = Renderer::DLSSModel::Convolutional;
    };

    // Every kind of anti-aliasing with all its presets, DLSS with both models.
    [[nodiscard]] std::vector<MeasuringStep> CreateMeasuringSteps();

    // Only the steps whose names begin with the text. Returns a message with all names if there is none.
    [[nodiscard]] std::expected<std::vector<MeasuringStep>, std::string> ChooseMeasuringSteps(std::vector<MeasuringStep> steps,
                                                                                              std::string_view name);

    // The direction for MeasuredLevel::wayToMiddle. The place of the player is X and Z.
    [[nodiscard]] glm::vec2 FindWayToMiddle(glm::vec2 playerPlace);

    // Plays the game by itself, once in every mode, and writes down how fast it was: --measure, for a computer that is not
    // here. In every mode the tank drives the same way, so the numbers and the pictures can be compared.
    //
    // Every frame lasts exactly one tick for the game, however long it really took. So the same frames are drawn in every
    // run, and the pictures of two builds can be compared pixel by pixel, see Tools/PictureComparer.
    //
    // A step in ticks: the game gets warm, is photographed, is measured while the tank drives, is photographed in motion,
    // stops, and is photographed twice more.
    //
    // The report is written anew after every step. If a mode ends the game, the results of the ones before are kept.
    class MeasuringRun
    {
    public:
        static constexpr int StartPictureTick = 30; // Early: saving the picture must not slow a measured frame down
        static constexpr int WarmUpTicks = 60;
        static constexpr int MeasuredTicks = 300;
        static constexpr int StoppingTicks = 60;

        // The report and the pictures go into the folder.
        MeasuringRun(std::filesystem::path directory, MeasuredComputer computer, MeasuredLevel level,
                     std::vector<MeasuringStep> steps);

        [[nodiscard]] bool IsFinished() const noexcept;

        // The one that runs now. Not after the end.
        [[nodiscard]] const MeasuringStep& GetStep() const;

        // True once at the start of every step: the level has to start anew.
        [[nodiscard]] bool TakeStepStart() noexcept;

        // What the player of the measurement wants in the next tick.
        [[nodiscard]] Input::TankControls GetControls() const;

        // In a battle an enemy explodes every second. So as many tanks burn at the same time in every mode, however well the
        // player fires.
        [[nodiscard]] bool IsEnemyExploding() const noexcept;

        [[nodiscard]] const MeasuredLevel& GetLevel() const noexcept;

        void FinishTick() noexcept;

        // Where to save the picture of this frame, if it is wanted. Asked for once in a frame, after its ticks.
        [[nodiscard]] std::optional<std::filesystem::path> TakePicturePath();

        struct FrameResult
        {
            FrameMeasurement measurement;
            std::span<const Renderer::PassTime> passes;
            std::uint64_t usedVideoMemory = 0;
            Platform::WindowSize pictureSize;
            bool isModeAvailable = true;
            bool isFocused = true;
        };

        // Called after the frame has been drawn.
        void FinishFrame(const FrameResult& result);

    private:
        void FinishStep(bool isModeAvailable);
        void WriteReport() const;

        std::filesystem::path m_directory;
        MeasuredComputer m_computer;
        MeasuredLevel m_level;
        std::vector<MeasuringStep> m_steps;
        std::vector<MeasuredMode> m_results;

        std::size_t m_stepIndex = 0;
        int m_tick = 0; // Since the start of the step
        int m_pictureCount = 0;
        bool m_isStepNew = true;
        FrameMeasurements m_measurements;
        MeasuredMode m_mode;
    };
}
