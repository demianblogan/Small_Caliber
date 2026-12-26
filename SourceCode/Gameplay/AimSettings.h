#pragma once

#include <array>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    enum class AimShape
    {
        Cross,
        Ring,
        Sight,
        Corners,
    };

    enum class AimPosition
    {
        Flat, // Lies in the world like a thing on the ground
        FacingScreen,
    };

    enum class AimColor
    {
        White,
        Green,
        Yellow,
        Orange,
        Red,
        Blue,
    };

    // The line that shows where the barrel points.
    enum class BarrelLine
    {
        None,
        Dotted,
        Solid,
        Fading,
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 4> AimShapeNames{"Cross", "Ring", "Sight", "Corners"};
    inline constexpr std::array<std::string_view, 2> AimPositionNames{"Flat", "Faces the Screen"};
    inline constexpr std::array<std::string_view, 6> AimColorNames{"White", "Green", "Yellow", "Orange", "Red", "Blue"};
    inline constexpr std::array<std::string_view, 4> BarrelLineNames{"None", "Dotted", "Solid", "Fading"};

    // How the aim of the player looks. It is a matter of taste, so the player chooses.
    struct AimSettings
    {
        static constexpr int MinSize = 50;
        static constexpr int MaxSize = 200;

        AimShape shape = AimShape::Cross;
        AimPosition position = AimPosition::Flat;
        AimColor color = AimColor::White; // Of the line, too
        int size = 100;                   // In percent
        BarrelLine line = BarrelLine::Dotted;

        bool operator==(const AimSettings&) const = default;
    };
}
