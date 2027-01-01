#pragma once

#include "UI/MissionNoteMotion.h"

struct ImFont;

namespace SmallCaliber::UI
{
    // Draws the missions of the level as a note of paper with two bookmarks: the red one for the main missions, the blue one
    // for the additional ones. Called like DrawArmorBar(). Without a font, the one of the tools is used.
    void DrawMissionNote(const MissionNoteMotion& motion, ImFont* handwriting, ImFont* numberFont);
}
