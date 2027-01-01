#include "Gameplay/TankBalance.h"

#include "Core/Files/TextFile.h"
#include "Core/Logging/Log.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace SmallCaliber::Gameplay
{
    using namespace Core;

    // Writes the keys in our order and not by the alphabet.
    using JSON = nlohmann::ordered_json;

    namespace
    {
        // Two digits after the point are enough. Without rounding, 14.3 would be written as 14.300000190734863.
        double Round(float value)
        {
            return std::round(static_cast<double>(value) * 100.0) / 100.0;
        }

        template <typename Numbers, std::size_t Count>
        void AddNumbers(const Numbers& numbers, const std::array<NumberProperty<Numbers>, Count>& properties, JSON& object)
        {
            for (const NumberProperty<Numbers>& property : properties)
                object[std::string(property.key)] = Round(numbers.*property.value / property.unit);
        }

        // The owner is a tank in the messages.
        template <typename Numbers, std::size_t Count>
        Numbers ParseNumbers(const JSON& parent, std::string_view owner,
                             const std::array<NumberProperty<Numbers>, Count>& properties)
        {
            const auto child = parent.find(owner);
            const JSON object = child != parent.end() && child->is_object() ? *child : JSON::object();

            Numbers numbers;
            for (const NumberProperty<Numbers>& property : properties)
            {
                const auto found = object.find(property.key);
                const bool isNumber = found != object.end() && found->is_number();
                const double value = isNumber ? found->template get<double>() : 0.0;
                if (isNumber && value >= property.min && value <= property.max)
                    numbers.*property.value = static_cast<float>(value) * property.unit;
                else
                    Log::Write(LogCategory::Gameplay, LogLevel::Warning,
                               "The balance of \"{}\" has no good value of \"{}\", the default is used", owner, property.key);
            }

            return numbers;
        }
    }

    std::string ConvertToJSON(const TankBalance& balance)
    {
        JSON root;
        AddNumbers(balance.player, HandlingProperties, root["player"]);
        for (std::size_t kind = 0; kind < EnemyNames.size(); ++kind)
        {
            JSON& enemy = root["enemies"][std::string(EnemyNames[kind])];
            AddNumbers(balance.enemies[kind], HandlingProperties, enemy);
            AddNumbers(balance.enemyRanges[kind], EnemyRangeProperties, enemy);
        }

        constexpr int Indent = 4;

        return root.dump(Indent) + '\n';
    }

    std::expected<TankBalance, std::string> ParseTankBalance(std::string_view JSONText)
    {
        // Without exceptions: a text that is not JSON gives a "discarded" value.
        const JSON root = JSON::parse(JSONText, nullptr, false);
        if (!root.is_object())
            return std::unexpected("The balance of the tanks is not valid JSON");

        TankBalance balance{.player = ParseNumbers(root, "player", HandlingProperties), .enemies = {}, .enemyRanges = {}};
        const auto found = root.find("enemies");
        const JSON enemies = found != root.end() && found->is_object() ? *found : JSON::object();
        for (std::size_t kind = 0; kind < EnemyNames.size(); ++kind)
        {
            balance.enemies[kind] = ParseNumbers(enemies, EnemyNames[kind], HandlingProperties);
            balance.enemyRanges[kind] = ParseNumbers(enemies, EnemyNames[kind], EnemyRangeProperties);
        }

        return balance;
    }

    TankBalanceFile::TankBalanceFile(std::filesystem::path gamePath, std::filesystem::path projectPath)
        : m_gamePath(std::move(gamePath))
        , m_projectPath(std::move(projectPath))
    {}

    TankBalance TankBalanceFile::Load()
    {
        const std::expected<TankBalance, std::string> balance = ReadTextFile(m_gamePath).and_then(ParseTankBalance);
        if (!balance.has_value())
            Log::Write(LogCategory::Gameplay, LogLevel::Warning, "The default balance is used: {}", balance.error());

        m_saved = balance.value_or(TankBalance{});

        return m_saved;
    }

    std::expected<void, std::string> TankBalanceFile::Save(const TankBalance& balance)
    {
        const std::string text = ConvertToJSON(balance);
        if (const auto written = WriteTextFile(m_gamePath, text); !written.has_value())
            return written;

        if (!m_projectPath.empty())
            if (const auto written = WriteTextFile(m_projectPath, text); !written.has_value())
                return written;

        m_saved = balance;

        return {};
    }

    const TankBalance& TankBalanceFile::GetSaved() const noexcept
    {
        return m_saved;
    }
}
