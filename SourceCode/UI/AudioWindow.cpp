#include "UI/AudioWindow.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <limits>
#include <ranges>
#include <string_view>

namespace SmallCaliber::UI
{
    using namespace Audio;

    namespace
    {
        constexpr int ColumnCount = 5;

        void DrawVolume(const char* name, int& percent)
        {
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.0f);
            ImGui::SliderInt(name, &percent, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp);
        }

        // Colored while it is on.
        void DrawSwitch(const char* name, const char* explanation, bool& isOn)
        {
            if (isOn)
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_CheckMark));
            const bool isClicked = ImGui::Button(name);
            if (isOn)
                ImGui::PopStyleColor();
            ImGui::SetItemTooltip("%s", explanation);
            if (isClicked)
                isOn = !isOn;
        }
    }

    void AudioWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool AudioWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    bool AudioWindow::IsSearched(Sound sound) const
    {
        const std::string_view wanted = m_search.data();
        const auto makeSmall = [](char letter) { return std::tolower(static_cast<unsigned char>(letter)); };

        return std::ranges::contains_subrange(Describe(sound).name, wanted, {}, makeSmall, makeSmall);
    }

    void AudioWindow::DrawSound(Sound sound, SoundMix& mix, SoundSystem& system)
    {
        const SoundDescription& description = Describe(sound);
        const auto index = static_cast<std::size_t>(sound);
        ImGui::PushID(static_cast<int>(index));
        ImGui::TableNextRow();

        ImGui::TableNextColumn();
        const bool isPreviewed = m_previewLoop == sound;
        if (ImGui::Button(isPreviewed ? "Stop" : "Play"))
        {
            if (description.isLoop)
                m_previewLoop = isPreviewed ? std::nullopt : std::optional(sound);
            else
                system.Play({.sound = sound});
        }

        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        if (system.IsPlaying(sound))
            ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_CheckMark), "%s", description.name.data());
        else
            ImGui::TextUnformatted(description.name.data());

        ImGui::TableNextColumn();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
        int percent = static_cast<int>(std::lround(mix.volumes[index] * 100.0f));
        if (ImGui::SliderInt("##Volume", &percent, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp))
            mix.volumes[index] = static_cast<float>(percent) / 100.0f;

        ImGui::TableNextColumn();
        DrawSwitch("M", "Mute this sound", m_isMuted[index]);
        ImGui::SameLine();
        DrawSwitch("S", "Solo: hear only such sounds", m_isSolo[index]);

        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        if (description.reach > 0.0f)
            ImGui::TextDisabled("%.0f m", static_cast<double>(description.reach));

        ImGui::PopID();
    }

    void AudioWindow::DrawCategory(SoundCategory category, SoundMix& mix, SoundSystem& system)
    {
        const char* name = SoundCategoryNames[static_cast<std::size_t>(category)].data();
        const auto isShown = [this, category](std::size_t index)
        { return Sounds[index].category == category && IsSearched(static_cast<Sound>(index)); };
        if (std::ranges::none_of(std::views::iota(std::size_t{0}, Sounds.size()), isShown))
            return;

        if (!ImGui::CollapsingHeader(name, ImGuiTreeNodeFlags_DefaultOpen))
            return;

        if (!ImGui::BeginTable(name, ColumnCount, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg))
            return;
        // Equal in all categories, or the sliders would not stand below each other.
        const float fontSize = ImGui::GetFontSize();
        ImGui::TableSetupColumn("Play", ImGuiTableColumnFlags_WidthFixed, fontSize * 3.0f);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthFixed, fontSize * 10.0f);
        for (std::size_t index = 0; index < Sounds.size(); ++index)
            if (isShown(index))
                DrawSound(static_cast<Sound>(index), mix, system);
        ImGui::EndTable();
    }

    void AudioWindow::Draw(AudioSettings& settings, SoundMix& mix, SoundMixFile& file, SoundSystem& system)
    {
        if (!m_isVisible)
            return;

        // At first below the bar of the console, and as high as the screen allows.
        const float fontSize = ImGui::GetFontSize();
        const ImVec2 screen = ImGui::GetMainViewport()->Size;
        ImGui::SetNextWindowPos(ImVec2(fontSize, fontSize * 3.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(fontSize * 36.0f, std::min(fontSize * 46.0f, screen.y - fontSize * 5.0f)),
                                 ImGuiCond_FirstUseEver);

        if (ImGui::Begin("Audio", &m_isVisible, ImGuiWindowFlags_NoCollapse))
        {
            ImGui::SeparatorText("Global settings");
            DrawVolume("Master", settings.master);
            DrawVolume("Music", settings.music);
            DrawVolume("Ambient", settings.ambient);
            DrawVolume("UI", settings.UI);
            DrawVolume("Effects", settings.effects);

            ImGui::SeparatorText("Mixer");
            // Gray while there is nothing to save.
            ImGui::BeginDisabled(mix == file.GetSaved());
            if (ImGui::Button("Save"))
                m_saveError = file.Save(mix).error_or("");
            ImGui::SameLine();
            if (ImGui::Button("Reset"))
                mix = file.GetSaved();
            ImGui::EndDisabled();

            ImGui::SameLine();
            const auto isOn = [](bool value) { return value; };
            ImGui::BeginDisabled(std::ranges::none_of(m_isMuted, isOn) && std::ranges::none_of(m_isSolo, isOn));
            if (ImGui::Button("Clear mute and solo"))
            {
                m_isMuted.fill(false);
                m_isSolo.fill(false);
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##Search", "Search", m_search.data(), m_search.size());
            if (!m_saveError.empty())
                ImGui::TextWrapped("Not saved: %s", m_saveError.c_str());

            if (ImGui::BeginChild("Sounds"))
                for (const SoundCategory category :
                     {SoundCategory::Effects, SoundCategory::Ambient, SoundCategory::UI, SoundCategory::Music})
                    DrawCategory(category, mix, system);
            ImGui::EndChild();
        }
        ImGui::End();

        if (!m_isVisible)
            m_previewLoop.reset();
    }

    SoundMix AudioWindow::CreateHeardMix(const SoundMix& mix) const
    {
        const bool isAnySolo = std::ranges::contains(m_isSolo, true);
        SoundMix heard = mix;
        for (std::size_t index = 0; index < Sounds.size(); ++index)
            if (m_isMuted[index] || (isAnySolo && !m_isSolo[index]))
                heard.volumes[index] = 0.0f;

        return heard;
    }

    std::optional<SoundLoop> AudioWindow::GetPreviewLoop() const
    {
        if (!m_previewLoop.has_value())
            return std::nullopt;

        return SoundLoop{.sound = *m_previewLoop, .source = std::numeric_limits<std::uint32_t>::max()};
    }
}
