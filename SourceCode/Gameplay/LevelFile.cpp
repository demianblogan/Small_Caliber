#include "Gameplay/LevelFile.h"

#include "Core/Files/BinaryFile.h"
#include "Core/Files/Path.h"
#include "Core/Files/TextFile.h"
#include "Gameplay/LevelBorder.h"
#include "Renderer/ImageData.h"

// Every value remembers where it stands in the text, so a message can name the line. The library gives its types other names
// then, so the other files that use it are not touched.
#define JSON_DIAGNOSTIC_POSITIONS 1
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <optional>
#include <span>
#include <system_error>
#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // Writes the keys in our order and not by the alphabet.
    using JSON = nlohmann::ordered_json;

    namespace
    {
        struct Range
        {
            float min = 0.0f;
            float max = 0.0f;
        };

        constexpr Range PlaceRange{-MaxLevelReach, MaxLevelReach};
        constexpr Range AngleRange{-360.0f, 360.0f};
        constexpr Range ScaleRange{MinThingScale, MaxThingScale};
        constexpr Range WidthRange{0.5f, 50.0f};
        constexpr Range RadiusRange{MinEllipseRadius, MaxEllipseRadius};
        constexpr Range MissionRadiusRange{MinMissionRadius, MaxMissionRadius};
        constexpr Range BlockSizeRange{MinBlockSize, MaxBlockSize};
        constexpr Range ColorRange{0.0f, 1.0f};
        constexpr Range BrightnessRange{0.0f, 100.0f};
        constexpr Range SunHeightRange{Renderer::SunLight::MinHeightInDegrees, Renderer::SunLight::MaxHeightInDegrees};

        // --- Writing ---

        // Three digits after the point are a millimeter. Whole numbers are written without a point.
        JSON ConvertNumber(float value)
        {
            constexpr double Precision = 1000.0;
            const auto thousandths = std::llround(static_cast<double>(value) * Precision);
            if (thousandths % 1000 == 0)
                return static_cast<std::int64_t>(thousandths / 1000);

            return static_cast<double>(thousandths) / Precision;
        }

        JSON ConvertPoint(glm::vec2 point)
        {
            return JSON::array({ConvertNumber(point.x), ConvertNumber(point.y)});
        }

        JSON ConvertPoints(std::span<const glm::vec2> points)
        {
            JSON list = JSON::array();
            for (const glm::vec2 point : points)
                list.push_back(ConvertPoint(point));

            return list;
        }

        JSON ConvertVector(const glm::vec3& vector)
        {
            return JSON::array({ConvertNumber(vector.x), ConvertNumber(vector.y), ConvertNumber(vector.z)});
        }

        void WriteUnlessUsual(JSON& object, const char* key, float value, float usual)
        {
            if (value != usual)
                object[key] = ConvertNumber(value);
        }

        template <typename Item, typename Convert>
        JSON ConvertList(const std::vector<Item>& items, const Convert& convert)
        {
            JSON list = JSON::array();
            for (const Item& item : items)
                list.push_back(convert(item));

            return list;
        }

        JSON ConvertLight(const Renderer::SceneLight& light)
        {
            JSON sun;
            sun["height_degrees"] = ConvertNumber(light.sun.heightInDegrees);
            sun["heading_degrees"] = ConvertNumber(light.sun.headingInDegrees);
            sun["color"] = ConvertVector(light.sun.color);
            sun["brightness"] = ConvertNumber(light.sun.brightness);

            JSON sky;
            sky["zenith_color"] = ConvertVector(light.sky.zenithColor);
            sky["horizon_color"] = ConvertVector(light.sky.horizonColor);
            sky["ground_color"] = ConvertVector(light.sky.groundColor);
            sky["brightness"] = ConvertNumber(light.sky.brightness);

            JSON object;
            object["sun"] = std::move(sun);
            object["sky"] = std::move(sky);
            object["cloud_shadow_percent"] = light.clouds.shadowStrength;

            return object;
        }

        JSON ConvertCorner(const BorderCorner& corner)
        {
            JSON object;
            object["place"] = ConvertPoint(corner.place);
            if (!corner.hasTape)
                object["has_tape"] = false;

            return object;
        }

        JSON ConvertEnemy(const EnemyPlace& enemy)
        {
            JSON object;
            object["kind"] = EnemyNames[static_cast<std::size_t>(enemy.kind)];
            if (enemy.id.has_value())
                object["id"] = *enemy.id;
            object["place"] = ConvertPoint(enemy.place);
            WriteUnlessUsual(object, "heading_degrees", enemy.headingInDegrees, 0.0f);
            if (enemy.order != EnemyOrder::Stand)
            {
                object["order"] = EnemyOrderNames[static_cast<std::size_t>(enemy.order)];
                if (NeedsRoute(enemy.order))
                    object["route"] = ConvertPoints(enemy.route);
                if (enemy.isRouteClosed)
                    object["is_route_closed"] = true;
            }
            if (enemy.ownRanges.has_value())
            {
                JSON ranges;
                for (const EnemyRangeProperty& property : EnemyRangeProperties)
                    ranges[std::string(property.key)] = ConvertNumber(*enemy.ownRanges.*property.value / property.unit);
                object["ranges"] = std::move(ranges);
            }
            if (enemy.isPursuitEndless)
                object["is_pursuit_endless"] = true;

            return object;
        }

        JSON ConvertMission(const Mission& mission)
        {
            JSON object = JSON::object();
            if (mission.type.has_value())
                object["type"] = MissionTypeNames[static_cast<std::size_t>(*mission.type)];
            if (!mission.text.empty())
                object["text"] = mission.text;
            if (mission.isAdditional)
                object["is_additional"] = true;
            if (mission.isHidden)
                object["is_hidden"] = true;
            if (mission.targets.has_value())
                object["targets"] = *mission.targets;
            if (mission.type == MissionType::ReachPlace)
            {
                object["place"] = ConvertPoint(mission.place);
                object["radius"] = ConvertNumber(mission.radius);
            }

            return object;
        }

        JSON ConvertRoad(const Road& road)
        {
            JSON object;
            object["width"] = ConvertNumber(road.width);
            object["has_grass_strip"] = road.hasGrassStrip;
            object["points"] = ConvertPoints(road.points);

            return object;
        }

        JSON ConvertPatch(const GroundPatch& patch)
        {
            JSON object;
            object["kind"] = PatchNames[static_cast<std::size_t>(patch.kind)];
            object["place"] = ConvertPoint(patch.place);
            object["radii"] = ConvertPoint(patch.radii);
            WriteUnlessUsual(object, "heading_degrees", patch.headingInDegrees, 0.0f);

            return object;
        }

        JSON ConvertStream(const Stream& stream)
        {
            JSON object;
            object["kind"] = StreamNames[static_cast<std::size_t>(stream.kind)];
            object["width"] = ConvertNumber(stream.width);
            object["has_edge_stones"] = stream.hasEdgeStones;
            object["points"] = ConvertPoints(stream.points);
            if (!stream.fords.empty())
                object["fords"] = ConvertPoints(stream.fords);

            return object;
        }

        JSON ConvertGrove(const Grove& grove)
        {
            constexpr Grove Usual;

            JSON object;
            object["kind"] = GroveNames[static_cast<std::size_t>(grove.kind)];
            object["place"] = ConvertPoint(grove.place);
            object["radii"] = ConvertPoint(grove.radii);
            WriteUnlessUsual(object, "heading_degrees", grove.headingInDegrees, Usual.headingInDegrees);
            if (grove.densityInPercent != Usual.densityInPercent)
                object["density_percent"] = grove.densityInPercent;
            if (grove.seed != Usual.seed)
                object["seed"] = grove.seed;

            return object;
        }

        // A plant or a prop.
        template <typename Place>
        JSON ConvertObject(const Place& place, std::span<const std::string_view> names)
        {
            JSON object;
            object["kind"] = names[static_cast<std::size_t>(place.kind)];
            object["place"] = ConvertPoint(glm::vec2(place.x, place.z));
            WriteUnlessUsual(object, "heading_degrees", place.headingInDegrees, 0.0f);
            WriteUnlessUsual(object, "scale", place.scale, 1.0f);

            return object;
        }

        JSON ConvertFence(const FenceRow& fence)
        {
            JSON object;
            object["kind"] = PropNames[static_cast<std::size_t>(fence.section)];
            object["place"] = ConvertPoint(glm::vec2(fence.x, fence.z));
            WriteUnlessUsual(object, "heading_degrees", fence.headingInDegrees, 0.0f);
            object["section_count"] = fence.sectionCount;

            return object;
        }

        JSON ConvertBlock(const Block& block)
        {
            JSON object;
            object["place"] = ConvertPoint(glm::vec2(block.x, block.z));
            object["size"] = ConvertVector(block.size);
            WriteUnlessUsual(object, "heading_degrees", block.headingInDegrees, 0.0f);
            object["color"] = ConvertVector(block.color);

            return object;
        }

        std::string FormatOnOneLine(const JSON& value)
        {
            if (!value.is_structured())
                return value.dump();

            std::string text;
            for (const auto& [key, item] : value.items())
            {
                if (!text.empty())
                    text += ", ";
                if (value.is_object())
                    text += JSON(key).dump() + ": ";
                text += FormatOnOneLine(item);
            }

            return value.is_object() ? '{' + text + '}' : '[' + text + ']';
        }

        // The library writes either all on one line or every number on its own. Here a value that is short enough takes one
        // line, a longer one is divided. Several objects in a list never share a line, so a change of one of them is one line
        // in Git.
        std::string Format(const JSON& value, std::size_t indent, bool isItemOfList = false)
        {
            constexpr std::size_t MaxLineLength = 120;
            constexpr std::size_t MaxItemLength = 140; // Room for a grove with all its values
            constexpr std::size_t IndentStep = 4;

            std::string line = FormatOnOneLine(value);
            const bool isWholeLevel = indent == 0;
            const bool isListOfObjects = value.is_array() && value.size() > 1 && value.front().is_object();
            const bool isShort = indent + line.size() <= (isItemOfList && value.is_object() ? MaxItemLength : MaxLineLength);
            if (!value.is_structured() || value.empty() || (isShort && !isWholeLevel && !isListOfObjects))
                return line;

            const std::string innerIndent(indent + IndentStep, ' ');
            std::string text;
            for (const auto& [key, item] : value.items())
            {
                if (!text.empty())
                    text += ",\n";
                text += innerIndent;
                if (value.is_object())
                    text += JSON(key).dump() + ": ";
                text += Format(item, indent + IndentStep, value.is_array());
            }

            const std::string outerIndent(indent, ' ');

            return value.is_object() ? "{\n" + text + '\n' + outerIndent + '}' : "[\n" + text + '\n' + outerIndent + ']';
        }

        // --- Reading ---

        // Reads values and remembers the first mistake. After one it goes on with usual values, so the functions that read a
        // level do not have to check every step.
        class LevelReader
        {
        public:
            explicit LevelReader(std::string_view text) noexcept
                : m_text(text)
            {}

            void Report(const JSON& value, std::string_view message)
            {
                if (!m_error.empty())
                    return;

                const std::size_t position = std::min(value.start_pos(), m_text.size());
                const auto line = std::ranges::count(m_text.substr(0, position), '\n') + 1;
                m_error = std::format("Line {}: {}", line, message);
            }

            [[nodiscard]] const std::string& GetError() const noexcept
            {
                return m_error;
            }

            // A key that nobody reads is most likely a slip of the pen.
            void CheckKeys(const JSON& object, std::initializer_list<std::string_view> keys)
            {
                if (!object.is_object())
                {
                    Report(object, "an object in {} is expected");
                    return;
                }

                for (const auto& [key, value] : object.items())
                    if (!std::ranges::contains(keys, std::string_view(key)))
                        Report(value, std::format("\"{}\" is not known here", key));
            }

            // nullptr if there is no such key.
            [[nodiscard]] static const JSON* Find(const JSON& object, std::string_view key)
            {
                if (!object.is_object())
                    return nullptr;

                const auto found = object.find(key);

                return found != object.end() ? &*found : nullptr;
            }

            // The same, but a missing key is a mistake.
            [[nodiscard]] const JSON* FindNeeded(const JSON& object, std::string_view key)
            {
                const JSON* const found = Find(object, key);
                if (found == nullptr)
                    Report(object, std::format("\"{}\" is missing", key));

                return found;
            }

            [[nodiscard]] float ConvertToFloat(const JSON& value, std::string_view key, Range range)
            {
                const double number = value.is_number() ? value.get<double>() : 0.0;
                if (value.is_number() && number >= range.min && number <= range.max)
                    return static_cast<float>(number);

                Report(value, std::format("\"{}\" has to be a number from {} to {}", key, range.min, range.max));

                return range.min;
            }

            [[nodiscard]] float ReadNumber(const JSON& object, std::string_view key, Range range)
            {
                const JSON* const value = FindNeeded(object, key);

                return value != nullptr ? ConvertToFloat(*value, key, range) : range.min;
            }

            [[nodiscard]] float ReadNumberOr(const JSON& object, std::string_view key, Range range, float usual)
            {
                const JSON* const value = Find(object, key);

                return value != nullptr ? ConvertToFloat(*value, key, range) : usual;
            }

            [[nodiscard]] int ConvertToWholeNumber(const JSON& value, std::string_view key, int min, int max)
            {
                if (value.is_number_integer())
                    if (const auto number = value.get<std::int64_t>(); number >= min && number <= max)
                        return static_cast<int>(number);

                Report(value, std::format("\"{}\" has to be a whole number from {} to {}", key, min, max));

                return min;
            }

            [[nodiscard]] int ReadWholeNumber(const JSON& object, std::string_view key, int min, int max)
            {
                const JSON* const value = FindNeeded(object, key);

                return value != nullptr ? ConvertToWholeNumber(*value, key, min, max) : min;
            }

            [[nodiscard]] int ReadWholeNumberOr(const JSON& object, std::string_view key, int min, int max, int usual)
            {
                const JSON* const value = Find(object, key);

                return value != nullptr ? ConvertToWholeNumber(*value, key, min, max) : usual;
            }

            [[nodiscard]] bool ReadFlagOr(const JSON& object, std::string_view key, bool usual)
            {
                const JSON* const value = Find(object, key);
                if (value == nullptr)
                    return usual;

                if (value->is_boolean())
                    return value->get<bool>();

                Report(*value, std::format("\"{}\" has to be true or false", key));

                return usual;
            }

            [[nodiscard]] std::string ReadText(const JSON& object, std::string_view key)
            {
                const JSON* const value = FindNeeded(object, key);
                if (value == nullptr)
                    return {};

                if (value->is_string())
                    return value->get<std::string>();

                Report(*value, std::format("\"{}\" has to be a text in quotation marks", key));

                return {};
            }

            [[nodiscard]] glm::vec2 ConvertToPoint(const JSON& value, std::string_view key, Range range)
            {
                if (value.is_array() && value.size() == 2)
                    return glm::vec2(ConvertToFloat(value[0], key, range), ConvertToFloat(value[1], key, range));

                Report(value, std::format("\"{}\" has to be two numbers: [x, z]", key));

                return glm::vec2(range.min);
            }

            [[nodiscard]] glm::vec2 ReadPoint(const JSON& object, std::string_view key, Range range)
            {
                const JSON* const value = FindNeeded(object, key);

                return value != nullptr ? ConvertToPoint(*value, key, range) : glm::vec2(range.min);
            }

            [[nodiscard]] glm::vec3 ReadVector(const JSON& object, std::string_view key, Range range)
            {
                const JSON* const value = FindNeeded(object, key);
                if (value == nullptr)
                    return glm::vec3(range.min);

                if (value->is_array() && value->size() == 3)
                    return glm::vec3(ConvertToFloat((*value)[0], key, range), ConvertToFloat((*value)[1], key, range),
                                     ConvertToFloat((*value)[2], key, range));

                Report(*value, std::format("\"{}\" has to be three numbers", key));

                return glm::vec3(range.min);
            }

            // The points of a curve. Two equal ones in a row would give it no direction.
            [[nodiscard]] std::vector<glm::vec2> ReadCurvePoints(const JSON& object)
            {
                std::vector<glm::vec2> points;
                const JSON* const list = FindNeeded(object, "points");
                if (list == nullptr)
                    return points;

                if (!list->is_array() || list->size() < 2)
                {
                    Report(*list, "\"points\" has to be a list of at least two points");
                    return points;
                }

                for (const JSON& item : *list)
                {
                    const glm::vec2 point = ConvertToPoint(item, "points", PlaceRange);
                    if (!points.empty() && point == points.back())
                        Report(item, "this point is the same as the one before it");
                    points.push_back(point);
                }

                return points;
            }

            // Empty if the text is not one of the names.
            [[nodiscard]] static std::optional<std::size_t> FindName(std::string_view name,
                                                                     std::span<const std::string_view> names)
            {
                const auto found = std::ranges::find(names, name);
                if (found == names.end())
                    return std::nullopt;

                return static_cast<std::size_t>(found - names.begin());
            }

            template <typename Enum>
            [[nodiscard]] Enum ReadKind(const JSON& object, std::span<const std::string_view> names)
            {
                const std::string name = ReadText(object, "kind");
                const std::optional<std::size_t> index = FindName(name, names);
                if (!index.has_value())
                    ReportUnknownKind(object, name);

                return static_cast<Enum>(index.value_or(0));
            }

            void ReportUnknownKind(const JSON& object, std::string_view name)
            {
                Report(object, std::format("there is no kind \"{}\" here", name));
            }

            // Calls the function for every item of a list. A level may leave the list out.
            template <typename Read>
            void ReadList(const JSON& object, std::string_view key, const Read& read)
            {
                const JSON* const list = Find(object, key);
                if (list == nullptr)
                    return;

                if (!list->is_array())
                {
                    Report(*list, std::format("\"{}\" has to be a list in []", key));
                    return;
                }

                for (const JSON& item : *list)
                    read(item);
            }

        private:
            std::string_view m_text;
            std::string m_error;
        };

        Renderer::SceneLight ReadLight(LevelReader& reader, const JSON& root)
        {
            Renderer::SceneLight light;
            const JSON* const object = reader.FindNeeded(root, "light");
            if (object == nullptr)
                return light;

            reader.CheckKeys(*object, {"sun", "sky", "cloud_shadow_percent"});
            light.clouds.shadowStrength = reader.ReadWholeNumber(*object, "cloud_shadow_percent", 0, 100);

            if (const JSON* const sun = reader.FindNeeded(*object, "sun"); sun != nullptr)
            {
                reader.CheckKeys(*sun, {"height_degrees", "heading_degrees", "color", "brightness"});
                light.sun.heightInDegrees = reader.ReadNumber(*sun, "height_degrees", SunHeightRange);
                light.sun.headingInDegrees = reader.ReadNumber(*sun, "heading_degrees", AngleRange);
                light.sun.color = reader.ReadVector(*sun, "color", ColorRange);
                light.sun.brightness = reader.ReadNumber(*sun, "brightness", BrightnessRange);
            }

            if (const JSON* const sky = reader.FindNeeded(*object, "sky"); sky != nullptr)
            {
                reader.CheckKeys(*sky, {"zenith_color", "horizon_color", "ground_color", "brightness"});
                light.sky.zenithColor = reader.ReadVector(*sky, "zenith_color", ColorRange);
                light.sky.horizonColor = reader.ReadVector(*sky, "horizon_color", ColorRange);
                light.sky.groundColor = reader.ReadVector(*sky, "ground_color", ColorRange);
                light.sky.brightness = reader.ReadNumber(*sky, "brightness", BrightnessRange);
            }

            return light;
        }

        std::vector<BorderCorner> ReadBorder(LevelReader& reader, const JSON& root)
        {
            std::vector<BorderCorner> border;
            const JSON* const list = reader.FindNeeded(root, "border");
            if (list == nullptr)
                return border;

            reader.ReadList(root, "border",
                            [&](const JSON& item)
                            {
                                reader.CheckKeys(item, {"place", "has_tape"});
                                const BorderCorner corner{.place = reader.ReadPoint(item, "place", PlaceRange),
                                                          .hasTape = reader.ReadFlagOr(item, "has_tape", true)};
                                if (!border.empty() && corner.place == border.back().place)
                                    reader.Report(item, "this corner is the same as the one before it");
                                border.push_back(corner);
                            });

            if (const std::optional<std::string> mistake = FindBorderMistake(border); mistake.has_value())
                reader.Report(*list, *mistake);

            return border;
        }

        // All of them are needed: with only some, a change of the kind would change half of the tank.
        EnemyRanges ReadRanges(LevelReader& reader, const JSON& object)
        {
            EnemyRanges ranges;
            for (const EnemyRangeProperty& property : EnemyRangeProperties)
                ranges.*property.value =
                    reader.ReadNumber(object, property.key, Range{property.min, property.max}) * property.unit;

            return ranges;
        }

        EnemyPlace ReadEnemy(LevelReader& reader, const JSON& object, std::span<const EnemyPlace> others)
        {
            reader.CheckKeys(object, {"kind", "id", "place", "heading_degrees", "order", "route", "is_route_closed", "ranges",
                                      "is_pursuit_endless"});

            EnemyPlace enemy{
                .kind = reader.ReadKind<EnemyKind>(object, EnemyNames),
                .place = reader.ReadPoint(object, "place", PlaceRange),
                .headingInDegrees = reader.ReadNumberOr(object, "heading_degrees", AngleRange, 0.0f),
                .isRouteClosed = reader.ReadFlagOr(object, "is_route_closed", false),
                .isPursuitEndless = reader.ReadFlagOr(object, "is_pursuit_endless", false),
            };
            if (reader.Find(object, "id") != nullptr)
            {
                enemy.id = reader.ReadWholeNumber(object, "id", 1, MaxEnemyID);
                if (std::ranges::contains(others, enemy.id, &EnemyPlace::id))
                    reader.Report(object, std::format("another enemy has the \"id\" {}, too", *enemy.id));
            }
            if (const JSON* const ranges = reader.Find(object, "ranges"); ranges != nullptr)
                enemy.ownRanges = ReadRanges(reader, *ranges);
            if (reader.Find(object, "order") != nullptr)
            {
                const std::string name = reader.ReadText(object, "order");
                const std::optional<std::size_t> order = LevelReader::FindName(name, EnemyOrderNames);
                if (!order.has_value())
                    reader.Report(object, std::format("there is no order \"{}\"", name));
                enemy.order = static_cast<EnemyOrder>(order.value_or(0));
            }
            reader.ReadList(object, "route", [&](const JSON& item)
                            { enemy.route.push_back(reader.ConvertToPoint(item, "route", PlaceRange)); });

            if (!NeedsRoute(enemy.order) && !enemy.route.empty())
                reader.Report(object, "a tank with a \"route\" needs the \"order\" Patrol or DriveTo");
            if (NeedsRoute(enemy.order) && enemy.route.empty())
                reader.Report(object, "this order needs a \"route\" with at least one point");
            if (enemy.order != EnemyOrder::Patrol && enemy.isRouteClosed)
                reader.Report(object, "only the route of a patrol can be closed");

            return enemy;
        }

        // Without a type or a text it is not finished, which is no mistake: the editor has to be able to save it.
        Mission ReadMission(LevelReader& reader, const JSON& object, std::span<const EnemyPlace> enemies)
        {
            Mission mission{
                .isAdditional = reader.ReadFlagOr(object, "is_additional", false),
                .isHidden = reader.ReadFlagOr(object, "is_hidden", false),
            };
            if (reader.Find(object, "text") != nullptr)
                mission.text = reader.ReadText(object, "text");
            if (reader.Find(object, "type") != nullptr)
            {
                const std::string name = reader.ReadText(object, "type");
                const std::optional<std::size_t> type = LevelReader::FindName(name, MissionTypeNames);
                if (!type.has_value())
                    reader.Report(object, std::format("there is no type of a mission \"{}\"", name));
                mission.type = static_cast<MissionType>(type.value_or(0));
            }

            if (mission.type == MissionType::ReachPlace)
            {
                reader.CheckKeys(object, {"type", "text", "is_additional", "is_hidden", "place", "radius"});
                mission.place = reader.ReadPoint(object, "place", PlaceRange);
                mission.radius = reader.ReadNumber(object, "radius", MissionRadiusRange);
            }
            else if (mission.type == MissionType::DestroyTargets)
            {
                reader.CheckKeys(object, {"type", "text", "is_additional", "is_hidden", "targets"});
                if (reader.Find(object, "targets") != nullptr)
                    mission.targets.emplace();
                reader.ReadList(object, "targets",
                                [&](const JSON& item)
                                {
                                    const int id = reader.ConvertToWholeNumber(item, "targets", 1, MaxEnemyID);
                                    mission.targets->push_back(id);
                                    if (!std::ranges::contains(enemies, std::optional(id), &EnemyPlace::id))
                                        reader.Report(item, std::format("no enemy has the \"id\" {}", id));
                                });
            }
            else
                reader.CheckKeys(object, {"type", "text", "is_additional", "is_hidden"});

            return mission;
        }

        Road ReadRoad(LevelReader& reader, const JSON& object)
        {
            reader.CheckKeys(object, {"width", "has_grass_strip", "points"});

            return Road{
                .points = reader.ReadCurvePoints(object),
                .width = reader.ReadNumber(object, "width", WidthRange),
                .hasGrassStrip = reader.ReadFlagOr(object, "has_grass_strip", true),
            };
        }

        GroundPatch ReadPatch(LevelReader& reader, const JSON& object)
        {
            reader.CheckKeys(object, {"kind", "place", "radii", "heading_degrees"});

            return GroundPatch{
                .kind = reader.ReadKind<PatchKind>(object, PatchNames),
                .place = reader.ReadPoint(object, "place", PlaceRange),
                .radii = reader.ReadPoint(object, "radii", RadiusRange),
                .headingInDegrees = reader.ReadNumberOr(object, "heading_degrees", AngleRange, 0.0f),
            };
        }

        Stream ReadStream(LevelReader& reader, const JSON& object)
        {
            reader.CheckKeys(object, {"kind", "width", "has_edge_stones", "points", "fords"});

            Stream stream{
                .kind = reader.ReadKind<StreamKind>(object, StreamNames),
                .points = reader.ReadCurvePoints(object),
                .width = reader.ReadNumber(object, "width", WidthRange),
                .hasEdgeStones = reader.ReadFlagOr(object, "has_edge_stones", true),
            };
            reader.ReadList(object, "fords", [&](const JSON& item)
                            { stream.fords.push_back(reader.ConvertToPoint(item, "fords", PlaceRange)); });
            if (stream.kind == StreamKind::River && !stream.fords.empty())
                reader.Report(object, "a river is too deep for a ford, it needs a bridge");

            return stream;
        }

        Grove ReadGrove(LevelReader& reader, const JSON& object)
        {
            constexpr Grove Usual;
            reader.CheckKeys(object, {"kind", "place", "radii", "heading_degrees", "density_percent", "seed"});

            return Grove{
                .kind = reader.ReadKind<GroveKind>(object, GroveNames),
                .place = reader.ReadPoint(object, "place", PlaceRange),
                .radii = reader.ReadPoint(object, "radii", RadiusRange),
                .headingInDegrees = reader.ReadNumberOr(object, "heading_degrees", AngleRange, Usual.headingInDegrees),
                .densityInPercent = reader.ReadWholeNumberOr(object, "density_percent", MinGroveDensity, MaxGroveDensity,
                                                             Usual.densityInPercent),
                .seed = reader.ReadWholeNumberOr(object, "seed", 1, MaxGroveSeed, Usual.seed),
            };
        }

        template <typename Place, typename Kind>
        Place ReadObjectPlace(LevelReader& reader, const JSON& object, std::size_t kind)
        {
            const glm::vec2 place = reader.ReadPoint(object, "place", PlaceRange);

            return Place{
                .kind = static_cast<Kind>(kind),
                .x = place.x,
                .z = place.y,
                .headingInDegrees = reader.ReadNumberOr(object, "heading_degrees", AngleRange, 0.0f),
                .scale = reader.ReadNumberOr(object, "scale", ScaleRange, 1.0f),
            };
        }

        // Plants and props are one list in the file: who writes a level does not have to know that the game treats them in
        // different ways.
        void ReadObject(LevelReader& reader, const JSON& object, Level& level)
        {
            reader.CheckKeys(object, {"kind", "place", "heading_degrees", "scale"});

            const std::string name = reader.ReadText(object, "kind");
            if (const auto plant = LevelReader::FindName(name, PlantNames); plant.has_value())
                level.plants.push_back(ReadObjectPlace<PlantPlace, PlantKind>(reader, object, *plant));
            else if (const auto prop = LevelReader::FindName(name, PropNames); prop.has_value())
                level.props.push_back(ReadObjectPlace<PropPlace, PropKind>(reader, object, *prop));
            else
                reader.ReportUnknownKind(object, name);
        }

        FenceRow ReadFence(LevelReader& reader, const JSON& object)
        {
            reader.CheckKeys(object, {"kind", "place", "heading_degrees", "section_count"});

            const auto section = reader.ReadKind<PropKind>(object, PropNames);
            if (section != PropKind::RailFence && section != PropKind::PicketFence)
                reader.Report(object, "a fence is a RailFence or a PicketFence");
            const glm::vec2 place = reader.ReadPoint(object, "place", PlaceRange);

            return FenceRow{
                .section = section,
                .x = place.x,
                .z = place.y,
                .headingInDegrees = reader.ReadNumberOr(object, "heading_degrees", AngleRange, 0.0f),
                .sectionCount = reader.ReadWholeNumber(object, "section_count", 1, MaxFenceSectionCount),
            };
        }

        Block ReadBlock(LevelReader& reader, const JSON& object)
        {
            reader.CheckKeys(object, {"place", "size", "heading_degrees", "color"});
            const glm::vec2 place = reader.ReadPoint(object, "place", PlaceRange);

            return Block{
                .x = place.x,
                .z = place.y,
                .size = reader.ReadVector(object, "size", BlockSizeRange),
                .headingInDegrees = reader.ReadNumberOr(object, "heading_degrees", AngleRange, 0.0f),
                .color = reader.ReadVector(object, "color", ColorRange),
            };
        }

        Level ReadLevel(LevelReader& reader, const JSON& root)
        {
            reader.CheckKeys(root, {"title", "light", "border", "land_margin", "player", "sight_percent", "hearing_percent",
                                    "enemies", "missions", "star_seconds", "roads", "patches", "streams", "groves", "objects",
                                    "fences", "blocks"});

            Level level;
            level.title = reader.ReadText(root, "title");
            level.light = ReadLight(reader, root);
            level.border = ReadBorder(reader, root);
            level.landMargin = reader.ReadWholeNumberOr(root, "land_margin", MinLandMargin, MaxLandMargin, UsualLandMargin);
            if (const JSON* const player = reader.FindNeeded(root, "player"); player != nullptr)
            {
                reader.CheckKeys(*player, {"place", "heading_degrees"});
                level.playerPlace = reader.ReadPoint(*player, "place", PlaceRange);
                level.playerHeadingInDegrees = reader.ReadNumberOr(*player, "heading_degrees", AngleRange, 0.0f);
            }

            level.senseConditions.sight =
                reader.ReadWholeNumberOr(root, "sight_percent", SenseConditions::Min, SenseConditions::Max, 100);
            level.senseConditions.hearing =
                reader.ReadWholeNumberOr(root, "hearing_percent", SenseConditions::Min, SenseConditions::Max, 100);

            const auto readInto = [&](std::string_view key, auto& items, const auto& read)
            { reader.ReadList(root, key, [&](const JSON& item) { items.push_back(read(reader, item)); }); };
            reader.ReadList(root, "enemies",
                            [&](const JSON& item) { level.enemies.push_back(ReadEnemy(reader, item, level.enemies)); });
            reader.ReadList(root, "missions",
                            [&](const JSON& item) { level.missions.push_back(ReadMission(reader, item, level.enemies)); });
            if (reader.Find(root, "star_seconds") != nullptr)
                level.starSeconds = reader.ReadWholeNumber(root, "star_seconds", MinStarSeconds, MaxStarSeconds);
            readInto("roads", level.roads, ReadRoad);
            readInto("patches", level.patches, ReadPatch);
            readInto("streams", level.streams, ReadStream);
            readInto("groves", level.groves, ReadGrove);
            readInto("fences", level.fences, ReadFence);
            readInto("blocks", level.blocks, ReadBlock);
            reader.ReadList(root, "objects", [&](const JSON& item) { ReadObject(reader, item, level); });

            return level;
        }

        // Null if there is no such file.
        std::expected<World::PaintedGround, std::string> LoadPaintedGround(const std::filesystem::path& path)
        {
            // As far as the ground of the largest level is seen, and a little more.
            constexpr int MaxSize = static_cast<int>((MaxLevelReach + 50.0f) * 2.0f * World::PaintPixelsPerMeter);

            std::error_code error;
            if (!std::filesystem::exists(path, error))
                return nullptr;

            const std::expected<std::vector<std::byte>, std::string> file = Core::ReadBinaryFile(path);
            if (!file.has_value())
                return std::unexpected(file.error());

            const std::expected<Renderer::ImageData, std::string> image = Renderer::DecodeImage(*file);
            if (!image.has_value())
                return std::unexpected(std::format("{}: {}", Core::ConvertToUTF8(path), image.error()));
            if (image->width % 2 != 0 || image->height % 2 != 0 || image->width > MaxSize || image->height > MaxSize)
                return std::unexpected(std::format("{}: the width and the height have to be even and at most {} pixels",
                                                   Core::ConvertToUTF8(path), MaxSize));

            return World::CreatePaintedGround(World::InvertStubble(*image));
        }
    }

    std::string ConvertToJSON(const Level& level)
    {
        JSON player;
        player["place"] = ConvertPoint(level.playerPlace);
        WriteUnlessUsual(player, "heading_degrees", level.playerHeadingInDegrees, 0.0f);

        JSON objects = ConvertList(level.plants, [](const PlantPlace& plant) { return ConvertObject(plant, PlantNames); });
        for (const PropPlace& prop : level.props)
            objects.push_back(ConvertObject(prop, PropNames));

        JSON root;
        root["title"] = level.title;
        root["light"] = ConvertLight(level.light);
        root["border"] = ConvertList(level.border, ConvertCorner);
        if (level.landMargin != UsualLandMargin)
            root["land_margin"] = level.landMargin;
        root["player"] = std::move(player);
        if (level.senseConditions.sight != 100)
            root["sight_percent"] = level.senseConditions.sight;
        if (level.senseConditions.hearing != 100)
            root["hearing_percent"] = level.senseConditions.hearing;

        const auto writeUnlessEmpty = [&root](const char* key, JSON list)
        {
            if (!list.empty())
                root[key] = std::move(list);
        };
        writeUnlessEmpty("enemies", ConvertList(level.enemies, ConvertEnemy));
        writeUnlessEmpty("missions", ConvertList(level.missions, ConvertMission));
        if (level.starSeconds.has_value())
            root["star_seconds"] = *level.starSeconds;
        writeUnlessEmpty("roads", ConvertList(level.roads, ConvertRoad));
        writeUnlessEmpty("patches", ConvertList(level.patches, ConvertPatch));
        writeUnlessEmpty("streams", ConvertList(level.streams, ConvertStream));
        writeUnlessEmpty("groves", ConvertList(level.groves, ConvertGrove));
        writeUnlessEmpty("objects", std::move(objects));
        writeUnlessEmpty("fences", ConvertList(level.fences, ConvertFence));
        writeUnlessEmpty("blocks", ConvertList(level.blocks, ConvertBlock));

        return Format(root, 0) + '\n';
    }

    std::expected<Level, std::string> ParseLevel(std::string_view JSONText)
    {
        JSON root;
        try
        {
            root = JSON::parse(JSONText);
        }
        catch (const JSON::parse_error& error)
        {
            return std::unexpected(std::format("The level is not valid JSON: {}", error.what()));
        }

        LevelReader reader(JSONText);
        Level level = ReadLevel(reader, root);
        if (!reader.GetError().empty())
            return std::unexpected(reader.GetError());

        return level;
    }

    std::filesystem::path GetPaintedGroundPath(const std::filesystem::path& levelPath)
    {
        std::filesystem::path name = levelPath.stem();
        name += "Ground.png";

        return levelPath.parent_path() / name;
    }

    std::expected<Level, std::string> LoadLevel(const std::filesystem::path& path)
    {
        const std::expected<std::string, std::string> text = Core::ReadTextFile(path);
        if (!text.has_value())
            return std::unexpected(text.error());

        std::expected<Level, std::string> level = ParseLevel(*text);
        if (!level.has_value())
            return std::unexpected(std::format("{}: {}", Core::ConvertToUTF8(path), level.error()));

        std::expected<World::PaintedGround, std::string> paintedGround = LoadPaintedGround(GetPaintedGroundPath(path));
        if (!paintedGround.has_value())
            return std::unexpected(std::move(paintedGround.error()));

        level->paintedGround = std::move(*paintedGround);

        std::expected<LevelTexts, std::string> texts = LoadLevelTexts(GetLevelTextsPath(path));
        if (!texts.has_value())
            return std::unexpected(std::move(texts.error()));

        level->texts = std::move(*texts);

        return level;
    }

    std::expected<void, std::string> SaveLevel(const std::filesystem::path& path, const Level& level)
    {
        return SavePaintedGround(path, level.paintedGround)
            .and_then([&] { return Core::WriteTextFile(path, ConvertToJSON(level)); });
    }

    std::expected<void, std::string> SavePaintedGround(const std::filesystem::path& levelPath,
                                                       const World::PaintedGround& paintedGround)
    {
        const std::filesystem::path path = GetPaintedGroundPath(levelPath);
        if (paintedGround != nullptr)
            return Renderer::EncodeImage(World::InvertStubble(*paintedGround))
                .and_then([&path](const std::vector<std::byte>& file) { return Core::WriteBinaryFile(path, file); });

        std::error_code error;
        std::filesystem::remove(path, error);
        if (error)
            return std::unexpected(std::format("The file {} could not be removed", Core::ConvertToUTF8(path)));

        return {};
    }
}
