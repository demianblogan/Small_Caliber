#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Editor/CatalogPictures.h"
#include "Editor/GroveBrush.h"
#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Editor/ThingCatalog.h"
#include "Gameplay/GameSession.h"
#include "Gameplay/Level.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Renderer/Camera.h"
#include "Renderer/ModelData.h"
#include "Renderer/Scene.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>

namespace SmallCaliber::Editor
{
    // Places things one by one: the designer chooses one in the catalog, it hangs at the mouse, and every click leaves one on
    // the level. A fence is drawn from post to post, a set of plants with a brush.
    class PlaceTool
    {
    public:
        // Lets go of a fence or a grove that has been begun: the level has changed in another way.
        void Stop() noexcept;

        // Called once per frame. Returns false if the designer wants to leave the tool.
        [[nodiscard]] bool Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                                  LevelHistory& history);

        // The wheel of the mouse turns the thing or changes the brush, and does not move the camera. A fence needs neither.
        [[nodiscard]] bool IsUsingWheel() const noexcept;

        // Shows the thing at the mouse. The session must have all models.
        void AddPreview(const Gameplay::Level& level, const Gameplay::GameSession& session, Renderer::Scene& scene);

        // The catalog and the window with the numbers of the thing.
        void Draw(const Renderer::Camera& camera, float aspectRatio, const CatalogPictures& pictures);

    private:
        void Choose(const ThingKind& kind);
        [[nodiscard]] bool IsBrushUsed() const noexcept;

        // Takes new random numbers, where the designer wants them.
        void Vary();

        // Where the thing goes that hangs at the mouse.
        [[nodiscard]] glm::vec2 FindPlace(const Gameplay::Level& level) const;

        void Click(LevelHistory& history);

        // Nothing if there is nothing to be placed at this moment.
        [[nodiscard]] std::optional<Gameplay::Level> CreatePreview() const;

        // Returns the height of the window.
        float DrawCatalog(const CatalogPictures& pictures);
        void DrawWindow();
        void DrawThingNumbers();
        [[nodiscard]] const char* GetHint() const;

        std::size_t m_group = 0;
        std::optional<ThingKind> m_kind;

        float m_headingInDegrees = 0.0f;
        bool m_isHeadingRandom = false;
        float m_sizeInPercent = 100.0f;
        bool m_isSizeRandom = false;
        float m_sizeVariation = 1.0f; // The random part, a factor
        float m_gridStep = 0.0f;      // In meters, 0 without a grid
        Core::RandomGenerator m_random;

        bool m_isMouseOverLevel = false;
        glm::vec2 m_mouseOnGround{0.0f};
        glm::vec2 m_place{0.0f};
        bool m_isAngleSnapped = false;
        std::optional<glm::vec2> m_fenceStart; // Its first post stands already
        Renderer::Bounds m_previewBounds;
        GroveBrush m_brush;

        Input::PressDetector m_turnPress;
        Input::PressDetector m_cancelPress;
    };
}
