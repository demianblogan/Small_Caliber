#pragma once

namespace SmallCaliber::UI
{
    // How large the designer has pulled the panels of the level editor. In percent of the height of the text, so that they fit
    // to every scale of the windows.
    struct EditorSettings
    {
        static constexpr int MinInspectorWidth = 1500;
        static constexpr int UsualInspectorWidth = 2200;
        static constexpr int MaxInspectorWidth = 8000;
        static constexpr int MinCatalogHeight = 300;
        static constexpr int MaxCatalogHeight = 6000;

        int inspectorWidth = UsualInspectorWidth;
        int catalogHeight = 0; // Of the tiles at the bottom. At 0 as much as they need

        bool operator==(const EditorSettings&) const = default;
    };
}
