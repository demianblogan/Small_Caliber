#pragma once

#include "Application/FrameMeasurements.h"
#include "Application/MeasurementReport.h"
#include "Input/TankControls.h"
#include "Renderer/AntiAliasing.h"
#include "Renderer/DLSSPreset.h"
#include "Renderer/FSRPreset.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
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
        Renderer::DLSSModel model = Renderer::DLSSModel::K; // Of DLSS
    };

    // Every kind of anti-aliasing with all its presets. Those of DLSS that need a slower model are measured with the fastest
    // one, too.
    [[nodiscard]] std::vector<MeasuringStep> CreateMeasuringSteps();

    // Plays the game by itself, once in every mode, and writes down how fast it was: --measure, for a computer that is not
    // here. In every mode the tank drives the same way, so the numbers and the pictures can be compared.
    //
    // A step in ticks: the game gets warm, is measured while the tank drives, is photographed in motion, stops, and is
    // photographed again.
    //
    // The report is written anew after every step. If a mode ends the game, the results of the ones before are kept.
    class MeasuringRun
    {
    public:
        static constexpr int WarmUpTicks = 60;
        static constexpr int MeasuredTicks = 300;
        static constexpr int StoppingTicks = 60;

        // The report and the pictures go into the folder.
        MeasuringRun(std::filesystem::path directory, MeasuredComputer computer, std::vector<MeasuringStep> steps);

        [[nodiscard]] bool IsFinished() const noexcept;

        // The one that runs now. Not after the end.
        [[nodiscard]] const MeasuringStep& GetStep() const;

        // True once at the start of every step: the level has to start anew.
        [[nodiscard]] bool TakeStepStart() noexcept;

        // What the player of the measurement wants in the next tick.
        [[nodiscard]] Input::TankControls GetControls() const;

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
