#include "UI/ArmorBar.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::UI
{
    namespace
    {
        using Motion = ArmorBarMotion;

        constexpr float BarWidth = Motion::CellPitch * Motion::CellCount - (Motion::CellPitch - Motion::CellWidth);
        constexpr float FrameWidth = 6.0f;

        constexpr glm::vec3 White(1.0f);
        constexpr glm::vec3 Black(0.0f);

        // Colors as they are on the screen.
        struct Tone
        {
            glm::vec3 light;
            glm::vec3 main;
            glm::vec3 dark;
            glm::vec3 number;
        };

        constexpr glm::vec3 FromBytes(int red, int green, int blue)
        {
            return glm::vec3(static_cast<float>(red), static_cast<float>(green), static_cast<float>(blue)) / 255.0f;
        }

        constexpr Tone Blue{FromBytes(124, 200, 255), FromBytes(23, 99, 224), FromBytes(10, 47, 134), FromBytes(18, 80, 192)};
        constexpr Tone Red{FromBytes(255, 154, 122), FromBytes(239, 61, 34), FromBytes(142, 22, 6), FromBytes(212, 42, 16)};

        ImU32 ToColor(const glm::vec3& color, float alpha = 1.0f)
        {
            return ImGui::ColorConvertFloat4ToU32(ImVec4(color.r, color.g, color.b, alpha));
        }

        // Turns and resizes what is drawn around a point, and brings it onto the screen.
        struct View
        {
            glm::vec2 origin{0.0f}; // On the screen
            float scale = 1.0f;
            float angle = 0.0f; // In radians, clockwise

            [[nodiscard]] glm::vec2 Show(glm::vec2 place) const
            {
                const float cosine = std::cos(angle);
                const float sine = std::sin(angle);

                return origin + scale * glm::vec2(place.x * cosine - place.y * sine, place.x * sine + place.y * cosine);
            }

            // The same with another middle, seen from this one.
            [[nodiscard]] View Move(glm::vec2 place, float growth = 1.0f, float turn = 0.0f) const
            {
                return View{.origin = Show(place), .scale = scale * growth, .angle = angle + turn};
            }
        };

        ImVec2 ToVector(glm::vec2 place)
        {
            return ImVec2(place.x, place.y);
        }

        // Dear ImGui can draw rounded shapes only in one color, so the colors of their corners are changed afterwards. The
        // smooth edge keeps its transparency.
        class Gradient
        {
        public:
            explicit Gradient(ImDrawList& list)
                : m_list(&list)
                , m_firstVertex(list.VtxBuffer.Size)
            {}

            // Both places are on the screen.
            void Paint(glm::vec2 start, const glm::vec3& startColor, glm::vec2 end, const glm::vec3& endColor) const
            {
                const glm::vec2 way = end - start;
                for (int index = m_firstVertex; index < m_list->VtxBuffer.Size; ++index)
                {
                    ImDrawVert& vertex = m_list->VtxBuffer[index];
                    const glm::vec2 place(vertex.pos.x, vertex.pos.y);
                    const float share = std::clamp(glm::dot(place - start, way) / glm::dot(way, way), 0.0f, 1.0f);
                    const ImU32 color = ToColor(glm::mix(startColor, endColor, share), 0.0f);
                    vertex.col = (vertex.col & IM_COL32_A_MASK) | (color & ~IM_COL32_A_MASK);
                }
            }

        private:
            ImDrawList* m_list;
            int m_firstVertex;
        };

        void FillRectangle(ImDrawList& list, const View& view, glm::vec2 corner, glm::vec2 size, float radius, ImU32 color)
        {
            list.AddRectFilled(ToVector(view.Show(corner)), ToVector(view.Show(corner + size)), color, radius * view.scale);
        }

        void FillPolygon(ImDrawList& list, const View& view, std::span<const glm::vec2> corners, ImU32 color)
        {
            std::vector<ImVec2> places;
            for (const glm::vec2 corner : corners)
                places.push_back(ToVector(view.Show(corner)));
            list.AddConvexPolyFilled(places.data(), static_cast<int>(places.size()), color);
        }

        // Corners in the order of the clock, as Dear ImGui needs them for smooth edges.
        std::array<glm::vec2, 8> CreateOctagon(float halfSize, float halfEdge)
        {
            return {glm::vec2(-halfEdge, -halfSize), glm::vec2(halfEdge, -halfSize), glm::vec2(halfSize, -halfEdge),
                    glm::vec2(halfSize, halfEdge),   glm::vec2(halfEdge, halfSize),  glm::vec2(-halfEdge, halfSize),
                    glm::vec2(-halfSize, halfEdge),  glm::vec2(-halfSize, -halfEdge)};
        }

        // The same octagon with all edges moved outwards.
        std::array<glm::vec2, 8> CreatePlate(float growth)
        {
            constexpr float HalfSize = 50.0f;
            constexpr float HalfEdge = 28.0f;
            constexpr float CornerGrowth = 0.4142f; // tan(22.5°)

            return CreateOctagon(HalfSize + growth, HalfEdge + growth * CornerGrowth);
        }

        // A plate of armor with four bolts in a square from -50 to 50.
        void DrawPlate(ImDrawList& list, const View& view, const Tone& tone)
        {
            constexpr float DarkEdge = 8.0f;
            constexpr float BoltPlace = 27.0f;
            constexpr float BoltRadius = 8.5f;

            constexpr int ShadowLayerCount = 4;
            const float pixel = 1.0f / view.scale; // Of the screen
            const float whiteEdge = FrameWidth * (100.0f / 39.0f);
            for (int layer = 0; layer < ShadowLayerCount; ++layer)
                FillPolygon(list, view.Move(glm::vec2(0.0f, 5.0f)), CreatePlate(whiteEdge + static_cast<float>(layer) * 4.0f),
                            ToColor(Black, 0.09f));
            FillPolygon(list, view, CreatePlate(whiteEdge), ToColor(White));
            FillPolygon(list, view, CreatePlate(0.0f), ToColor(tone.dark));

            const Gradient gradient(list);
            FillPolygon(list, view, CreatePlate(-DarkEdge), ToColor(White));
            gradient.Paint(view.Show(glm::vec2(0.0f, -50.0f)), tone.light, view.Show(glm::vec2(0.0f, 40.0f)), tone.main);

            // Two stripes of light, cut off at the dark edge.
            constexpr std::array WideStripe{glm::vec2(-8.9f, -42.0f), glm::vec2(13.1f, -42.0f), glm::vec2(-17.1f, 42.0f),
                                            glm::vec2(-24.7f, 42.0f), glm::vec2(-35.3f, 31.4f)};
            constexpr std::array NarrowStripe{glm::vec2(23.1f, -42.0f), glm::vec2(24.7f, -42.0f), glm::vec2(29.4f, -37.3f),
                                              glm::vec2(0.9f, 42.0f), glm::vec2(-7.1f, 42.0f)};
            FillPolygon(list, view, WideStripe, ToColor(White, 0.42f));
            FillPolygon(list, view, NarrowStripe, ToColor(White, 0.42f));

            for (const float x : {-BoltPlace, BoltPlace})
                for (const float y : {-BoltPlace, BoltPlace})
                {
                    list.AddCircleFilled(ToVector(view.Show(glm::vec2(x, y))), BoltRadius * view.scale, ToColor(tone.dark));
                    const glm::vec2 shine = glm::vec2(x, y) - BoltRadius * glm::vec2(0.2f, 0.25f);
                    list.AddCircleFilled(ToVector(view.Show(shine)), std::max(BoltRadius * 0.5f, pixel) * view.scale,
                                         ToColor(tone.light));
                }
        }

        void DrawCells(ImDrawList& list, const View& view, const Motion& motion, const Tone& tone)
        {
            constexpr float Radius = 4.0f;
            constexpr glm::vec3 Empty = FromBytes(217, 224, 230);
            constexpr glm::vec3 PulseColor = FromBytes(255, 235, 120);
            constexpr glm::vec2 Size(Motion::CellWidth, Motion::CellHeight);

            const std::array<Motion::Cell, Motion::CellCount> cells = motion.FindCells();
            for (std::size_t index = 0; index < cells.size(); ++index)
            {
                const auto& [fill, jump] = cells[index];
                const glm::vec2 corner(static_cast<float>(index) * Motion::CellPitch, 0.0f);
                FillRectangle(list, view, corner, Size, Radius, ToColor(Empty));
                FillRectangle(list, view, corner + glm::vec2(2.0f, 0.0f), glm::vec2(Size.x - 4.0f, 3.0f), 0.0f,
                              ToColor(FromBytes(60, 80, 100), 0.16f));
                if (fill <= 0.0f)
                    continue;

                // A part of a cell is a whole one that is cut off.
                const glm::vec2 size = Size * glm::vec2(1.0f + 0.16f * jump, 1.0f + 0.35f * jump);
                const glm::vec2 start = corner + (Size - size) * 0.5f;
                const glm::vec2 end = start + size * glm::vec2(fill, 1.0f);
                list.PushClipRect(ToVector(view.Show(start) - 1.0f),
                                  ToVector(view.Show(end) + glm::vec2(fill < 1.0f ? 0.0f : 1.0f, 1.0f)), true);
                const Gradient gradient(list);
                FillRectangle(list, view, start, size, Radius, ToColor(White));
                gradient.Paint(view.Show(start), glm::mix(tone.light, White, 0.8f * jump),
                               view.Show(start + glm::vec2(0.0f, size.y)), glm::mix(tone.main, White, 0.8f * jump));
                FillRectangle(list, view, start, glm::vec2(size.x, size.y * 0.3f), Radius, ToColor(White, 0.28f));
                if (const float pulse = motion.CalculatePulse(); pulse > 0.0f)
                    FillRectangle(list, view, start, size, Radius, ToColor(PulseColor, 0.35f * pulse));
                list.PopClipRect();
            }
        }

        // Flashes white, turns orange and gets cracks.
        void DrawLostPiece(ImDrawList& list, const View& view, const Motion::LostPiece& piece)
        {
            constexpr float FlashTime = 0.09f; // In seconds
            constexpr float RedShare = 0.55f;  // Of its life

            const float share = piece.age / Motion::PieceLife;
            const float alpha = 1.0f - share * share;
            const glm::vec2 size((piece.end - piece.start) * Motion::CellWidth, Motion::CellHeight);
            const glm::vec2 middle(static_cast<float>(piece.cell) * Motion::CellPitch + piece.start * Motion::CellWidth +
                                       size.x * 0.5f,
                                   size.y * 0.5f);
            const glm::vec2 grown = size * glm::vec2(1.0f + 0.25f * share, 1.0f + 0.5f * share);
            const glm::vec3 color = piece.age < FlashTime ? White
                                    : share < RedShare    ? FromBytes(255, 177, 60)
                                                          : FromBytes(255, 90, 36);
            FillRectangle(list, view, middle - grown * 0.5f, grown, 4.0f, ToColor(color, alpha));
            if (piece.age < FlashTime)
                return;

            const auto find = [&](float x, float y) { return ToVector(view.Show(middle + grown * glm::vec2(x, y))); };
            const ImU32 crackColor = ToColor(FromBytes(90, 20, 0), 0.8f * alpha);
            const float width = 1.8f * view.scale;
            const std::array crack{find(-0.2f, -0.5f), find(0.05f, -0.1f), find(-0.1f, 0.15f), find(0.2f, 0.5f)};
            list.AddPolyline(crack.data(), static_cast<int>(crack.size()), crackColor, ImDrawFlags_None, width);
            list.AddLine(find(0.05f, -0.1f), find(0.45f, -0.25f), crackColor, width);
        }

        void DrawShard(ImDrawList& list, const View& view, const Motion::Shard& shard, const Tone& tone)
        {
            if (shard.age < 0.0f)
                return;

            const float alpha = std::clamp((shard.life - shard.age) * 4.0f, 0.0f, 1.0f);
            const View shardView = view.Move(shard.position, 1.0f, shard.angle);
            const auto createCorners = [&](float radius)
            {
                std::vector<glm::vec2> corners;
                for (int corner = 0; corner < shard.cornerCount; ++corner)
                {
                    const float angle =
                        glm::two_pi<float>() * static_cast<float>(corner) / static_cast<float>(shard.cornerCount);
                    corners.push_back(radius * glm::vec2(std::cos(angle), 0.75f * std::sin(angle)));
                }

                return corners;
            };
            FillPolygon(list, shardView, createCorners(shard.radius + 2.0f), ToColor(White, alpha));
            FillPolygon(list, shardView, createCorners(shard.radius), ToColor(tone.main, alpha));
        }

        // Light without an edge: white in the middle, then orange.
        void DrawFlash(ImDrawList& list, const View& view, float radius, float strength)
        {
            constexpr int SideCount = 32;
            constexpr float OrangePlace = 0.4f; // Of the radius

            const auto addVertex = [&](glm::vec2 place, ImU32 color)
            { list.PrimWriteVtx(ToVector(view.Show(place)), ImGui::GetFontTexUvWhitePixel(), color); };
            const auto addTriangle = [&](unsigned int first, unsigned int second, unsigned int third)
            {
                for (const unsigned int index : {first, second, third})
                    list.PrimWriteIdx(static_cast<ImDrawIdx>(index));
            };

            constexpr int TriangleCount = SideCount * 3;
            list.PrimReserve(TriangleCount * 3, 1 + SideCount * 2);
            const unsigned int middle = list._VtxCurrentIdx;
            for (unsigned int side = 0; side < SideCount; ++side)
            {
                const unsigned int inner = middle + 1 + side * 2;
                const unsigned int nextInner = middle + 1 + (side + 1) % SideCount * 2;
                addTriangle(middle, inner, nextInner);
                addTriangle(inner, inner + 1, nextInner + 1);
                addTriangle(inner, nextInner + 1, nextInner);
            }
            addVertex(glm::vec2(0.0f), ToColor(White, strength));
            for (int side = 0; side < SideCount; ++side)
            {
                const float angle = glm::two_pi<float>() * static_cast<float>(side) / static_cast<float>(SideCount);
                const glm::vec2 edge = radius * glm::vec2(std::cos(angle), std::sin(angle));
                addVertex(edge * OrangePlace, ToColor(FromBytes(255, 177, 60), strength));
                addVertex(edge, ToColor(FromBytes(255, 120, 30), 0.0f));
            }
        }

        // The place is the left end of the middle line of the digits.
        void DrawNumber(ImDrawList& list, const View& view, glm::vec2 place, int number, float height, const glm::vec3& color,
                        ImFont* font)
        {
            constexpr int EdgeCopyCount = 16;
            constexpr float EdgeWidth = 0.12f;   // Of the height
            constexpr float LineHeight = 1.3f;   // Of Tektur: Dear ImGui measures the whole line and not the letters
            constexpr float DigitMiddle = 0.36f; // Above the line on which they stand

            const std::string text = std::format("{}", number);
            ImFont* usedFont = font != nullptr ? font : ImGui::GetFont();
            const float size = height * LineHeight * view.scale;
            const float ascent = usedFont->GetFontBaked(size)->Ascent;
            const glm::vec2 corner = view.Show(place) + glm::vec2(0.0f, height * DigitMiddle * view.scale - ascent);
            const auto write = [&](glm::vec2 shift, ImU32 textColor)
            { list.AddText(usedFont, size, ToVector(corner + shift), textColor, text.c_str()); };

            const float edge = height * EdgeWidth * view.scale;
            for (int copy = 0; copy < EdgeCopyCount; ++copy)
            {
                const float angle = glm::two_pi<float>() * static_cast<float>(copy) / static_cast<float>(EdgeCopyCount);
                write(edge * glm::vec2(std::cos(angle), std::sin(angle)), ToColor(White));
            }
            write(glm::vec2(0.0f), ToColor(color));
        }
    }

    void DrawArmorBar(const ArmorBarMotion& motion, ImFont* font)
    {
        constexpr glm::vec2 ScreenSize(1920.0f, 1080.0f);
        constexpr float BottomMargin = 40.0f;
        constexpr float MiddleShift = 12.0f; // The plate is wider than the number
        constexpr float PlateHeight = (Motion::CellHeight + 2.0f * FrameWidth) * 1.35f;
        constexpr float PlateGap = 12.0f;
        constexpr float NumberGap = 22.0f;
        constexpr float NumberHeight = 34.0f;
        constexpr float FlashRadius = 34.0f;

        ImDrawList& list = *ImGui::GetBackgroundDrawList();
        const Tone& tone = motion.IsLow() ? Red : Blue;
        const float age = motion.GetHitAge();
        const float kick = std::exp(-7.0f * age) * motion.GetHitPower();

        const glm::vec2 screen(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);
        const float scale = std::min(screen.x / ScreenSize.x, screen.y / ScreenSize.y);
        const View screenView{.origin = glm::vec2(screen.x * 0.5f, screen.y), .scale = scale};
        const View view = screenView.Move(glm::vec2(-BarWidth * 0.5f + MiddleShift + 6.0f * kick * std::sin(62.0f * age),
                                                    -BottomMargin - Motion::CellHeight + 3.0f * kick * std::sin(47.0f * age)));

        constexpr int ShadowLayerCount = 5;
        for (int layer = 0; layer < ShadowLayerCount; ++layer)
        {
            const float width = FrameWidth + static_cast<float>(layer) * 1.8f;
            FillRectangle(list, view, glm::vec2(-width, 3.0f - width), glm::vec2(BarWidth, Motion::CellHeight) + 2.0f * width,
                          width + 3.0f, ToColor(Black, 0.08f));
        }
        FillRectangle(list, view, glm::vec2(-FrameWidth), glm::vec2(BarWidth, Motion::CellHeight) + 2.0f * FrameWidth, 9.0f,
                      ToColor(White));
        DrawCells(list, view, motion, tone);
        for (const Motion::LostPiece& piece : motion.GetLostPieces())
            DrawLostPiece(list, view, piece);

        constexpr float Middle = Motion::CellHeight * 0.5f;
        const glm::vec2 platePlace(-PlateGap - PlateHeight * 0.5f, Middle);
        const float plateScale = (PlateHeight - 2.0f * FrameWidth) / 100.0f;
        DrawPlate(list,
                  view.Move(platePlace, plateScale * (1.0f + 0.22f * kick + 0.06f * motion.CalculatePulse()),
                            0.22f * kick * std::sin(40.0f * age)),
                  tone);
        constexpr float WeakestFlash = 0.05f;
        if (const float flash = std::exp(-9.0f * age); flash > WeakestFlash)
            DrawFlash(list, view.Move(platePlace), FlashRadius, 0.75f * flash);

        constexpr float RedNumberTime = 0.25f; // In seconds after a hit
        DrawNumber(list, view, glm::vec2(BarWidth + NumberGap, Middle), static_cast<int>(std::ceil(motion.GetArmor())),
                   NumberHeight * (1.0f + 0.3f * kick), age < RedNumberTime ? Red.main : tone.number, font);
        for (const Motion::Shard& shard : motion.GetShards())
            DrawShard(list, view, shard, tone);
    }
}
