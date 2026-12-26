#include "Gameplay/TankBalance.h"

#include "Core/Files/TextFile.h"
#include "Core/Logging/Log.h"

#include <nlohmann/json.hpp>

#include <cmath>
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

        JSON ConvertHandling(const TankHandling& handling)
        {
            JSON object;
            for (const HandlingProperty& property : HandlingProperties)
                object[std::string(property.key)] = Round(handling.*property.value / property.unit);

            return object;
        }

        TankHandling ParseHandling(const JSON& object)
        {
            TankHandling handling;
            for (const HandlingProperty& property : HandlingProperties)
            {
                const auto found = object.find(property.key);
                const bool isNumber = found != object.end() && found->is_number();
                const double value = isNumber ? found->get<double>() : 0.0;
                if (isNumber && value >= property.min && value <= property.max)
                    handling.*property.value = static_cast<float>(value) * property.unit;
                else
                    Log::Write(LogCategory::Gameplay, LogLevel::Warning,
                               "The balance has no good value of \"{}\", the default is used", property.key);
            }

            return handling;
        }
    }

    std::string ConvertToJSON(const TankBalance& balance)
    {
        JSON root;
        root["player"] = ConvertHandling(balance.player);

        constexpr int Indent = 4;

        return root.dump(Indent) + '\n';
    }

    std::expected<TankBalance, std::string> ParseTankBalance(std::string_view JSONText)
    {
        // Without exceptions: a text that is not JSON gives a "discarded" value.
        const JSON root = JSON::parse(JSONText, nullptr, false);
        if (!root.is_object())
            return std::unexpected("The balance of the tanks is not valid JSON");

        const auto player = root.find("player");
        const bool hasPlayer = player != root.end() && player->is_object();

        return TankBalance{.player = ParseHandling(hasPlayer ? *player : JSON::object())};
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
