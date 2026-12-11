#include "modes/WeatherMode.h"

#include "constants/HomeAssistant.h"
#include "constants/Kortlinje.h"
#include "constants/secrets.h"
#include "extensions/MqttExtension.h"
#include "fonts/KortlinjeFont.h"
#include "handlers/BitmapHandler.h"
#include "handlers/ConfigHandler.h"
#include "handlers/HttpHandler.h"
#include "handlers/TextHandler.h"
#include "services/ConnectivityService.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"
#include "services/ModesService.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <meta>
#include <string>
#include <utility>
#include <vector>

void WeatherMode::begin()
{
    if (provider.load(std::memory_order_acquire) != nullptr)
    {
        return;
    }
    const Provider *selected{nullptr};
    std::string _provider{};
    if (ConfigHandler::get(name, "provider", _provider))
    {
        selected = findProvider(_provider);
    }
    if (selected == nullptr)
    {
        selected = &providers[0U];
    }
    const Provider *expected{nullptr};
    if (provider.compare_exchange_strong(expected, selected, std::memory_order_acq_rel))
    {
        transmit(selected->name);
    }
}

void WeatherMode::handle()
{
    if (const Provider *const _provider{provider.load(std::memory_order_acquire)}; _provider != activeProvider)
    {
        activeProvider = _provider;
        if (activeProvider == nullptr)
        {
            return;
        }
        urls = activeProvider->urls;
        tick = true;
        static_cast<void>(ModesService::addTimer(-static_cast<int64_t>(0b1U << 29U), &onTimer));
    }
    if (!tick)
    {
        return;
    }
    tick = false;
    if (urls.empty() || !ConnectivityService::isConnected())
    {
        return;
    }
    std::vector<char> body{};
    const int status{HttpHandler::get(urls.back(), body, "application/json")};
    if (provider.load(std::memory_order_acquire) != activeProvider)
    {
        return;
    }
    if (status == 200)
    {
        if (const auto result{activeProvider->parse({body.data(), body.size()})}; result.has_value())
        {
            const auto [condition, temperature]{result.value()};
            draw(condition, temperature);
            return;
        }
        urls = urls.first(urls.size() - 1U);
    }
    else if (status >= 400 && status < 500 && status != 408 && status != 429)
    {
        urls = urls.first(urls.size() - 1U);
    }
    else
    {
        return;
    }
    if (urls.empty())
    {
        ModesService::cancelTimer();
    }
    else
    {
        tick = true;
    }
}

void WeatherMode::draw(Condition condition, int16_t temperature)
{
    const BitmapHandler bitmap(getSign(condition));
    const KortlinjeFont font{};
    if constexpr (Kortlinje::device::temperature_unit == "K")
    {
        const TextHandler text(std::format("{}K", temperature), font);
        const uint16_t textWidth{text.getWidth()};
        const uint8_t marginsX{
            static_cast<uint8_t>(std::max(0,
                                          static_cast<int>(Display::grid::columns) -
                                              static_cast<int>(bitmap.getWidth()) - static_cast<int>(textWidth)) /
                                 3)};
        DisplayService::fillFrame(false);
        bitmap.draw(marginsX);
        text.draw(Display::grid::maxX - textWidth - marginsX);
    }
    else
    {
        const TextHandler text(std::format("{}°", temperature), font);
        const uint16_t textWidth{text.getWidth()};
        const uint8_t marginsX{
            static_cast<uint8_t>(std::max(0,
                                          static_cast<int>(Display::grid::columns) -
                                              static_cast<int>(bitmap.getWidth()) - static_cast<int>(textWidth)) /
                                 3)};
        DisplayService::fillFrame(false);
        bitmap.draw(marginsX);
        text.draw(Display::grid::maxX - textWidth - marginsX);
    }
}

const WeatherMode::Provider *WeatherMode::findProvider(std::string_view providerName)
{
    for (const Provider &entry : providers)
    {
        if (entry.name == providerName)
        {
            return &entry;
        }
    }
    return nullptr;
}

consteval std::string WeatherMode::formatCoordinate(float value)
{
    const bool negative{value < 0.F};
    const double absVal{negative ? -static_cast<double>(value) : static_cast<double>(value)};
    const uint64_t scaled{static_cast<uint64_t>((absVal * 1e4) + 5e-1)};
    std::string out{};
    if (negative && scaled != 0U)
    {
        out.push_back('-');
    }
    std::array<char, 16U> buf{};
    char *const end{std::to_chars(buf.data(), buf.data() + buf.size(), scaled / 10'000U).ptr};
    out.append(buf.data(), end);
    out.push_back('.');
    const uint64_t frac{scaled % 10'000U};
    out.push_back(static_cast<char>('0' + (frac / 1'000U)));
    out.push_back(static_cast<char>('0' + ((frac / 100U) % 10U)));
    out.push_back(static_cast<char>('0' + ((frac / 10U) % 10U)));
    out.push_back(static_cast<char>('0' + (frac % 10U)));
    return out;
}

template <typename T>
std::optional<WeatherMode::Condition>
WeatherMode::getCondition(T code,
                          std::type_identity_t<std::span<const std::pair<Condition, std::span<const T>>>> codesets)
{
    for (const auto &[cond, codes] : codesets)
    {
        if (std::find(codes.begin(), codes.end(), code) != codes.end())
        {
            return cond;
        }
    }
    return std::nullopt;
}

std::span<const uint16_t> WeatherMode::getSign(Condition cond)
{
    switch (cond)
    {
    case Condition::CLEAR:
        return bitmapClear;
    case Condition::CLOUDY:
        return bitmapCloudy;
    case Condition::CLOUDY_PARTLY:
        return bitmapCloudyPartly;
    case Condition::FOG:
        return bitmapFog;
    case Condition::RAIN:
        return bitmapRain;
    case Condition::SNOW:
        return bitmapSnow;
    case Condition::THUNDER:
        return bitmapThunder;
    case Condition::WIND:
        return bitmapWind;
    }
    return {};
}

/**
 * @brief Registers the weather provider selector with Home Assistant.
 *
 * @param discovery Home Assistant discovery document to update.
 * @param unique Prefix used to construct the selector's unique identifier.
 */
void WeatherMode::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    constexpr std::string_view id{std::define_static_string(std::string{name} + "_provider")};
    JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
    component[HomeAssistant::Abbreviations::command_template].set(R"({"provider":"{{value}}"})");
    component[HomeAssistant::Abbreviations::command_topic].set(
        std::define_static_string(std::string{stateTopic} + "/set"));
    component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
    component[HomeAssistant::Abbreviations::entity_category].set("config");
    component[HomeAssistant::Abbreviations::icon].set("mdi:weather-partly-cloudy");
    component[HomeAssistant::Abbreviations::name].set(std::define_static_string(std::string{name} + " provider"));
    JsonArray options{component[HomeAssistant::Abbreviations::options].to<JsonArray>()};
    for (const Provider &_provider : providers)
    {
        options.add(_provider.name);
    }
    component[HomeAssistant::Abbreviations::platform].set("select");
    component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
    component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
    component[HomeAssistant::Abbreviations::value_template].set("{{value_json.provider}}");
}

void WeatherMode::onReceive(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(source);
    if (payload["provider"].is<std::string_view>())
    {
        setProvider(payload["provider"].as<std::string_view>());
    }
}

bool __time_critical_func(WeatherMode::onTimer)(repeating_timer_t *rt)
{
    static_cast<WeatherMode *>(rt->user_data)->tick = true;
    return true;
}

std::optional<std::pair<WeatherMode::Condition, int16_t>> WeatherMode::parseOpenMeteo(std::string_view body)
{
    static constexpr std::array<uint8_t, 1U> codesClear{0U};
    static constexpr std::array<uint8_t, 1U> codesCloudy{3U};
    static constexpr std::array<uint8_t, 2U> codesCloudyPartly{1U, 2U};
    static constexpr std::array<uint8_t, 2U> codesFog{45U, 48U};
    static constexpr std::array<uint8_t, 13U> codesRain{
        51U, 53U, 55U, 56U, 57U, 61U, 63U, 65U, 66U, 67U, 80U, 81U, 82U};
    static constexpr std::array<uint8_t, 6U> codesSnow{71U, 73U, 75U, 77U, 85U, 86U};
    static constexpr std::array<uint8_t, 3U> codesThunder{95U, 96U, 99U};
    static constexpr std::array<std::pair<Condition, std::span<const uint8_t>>, 7U> codesets{{
        {Condition::CLEAR, codesClear},
        {Condition::CLOUDY, codesCloudy},
        {Condition::CLOUDY_PARTLY, codesCloudyPartly},
        {Condition::FOG, codesFog},
        {Condition::RAIN, codesRain},
        {Condition::SNOW, codesSnow},
        {Condition::THUNDER, codesThunder},
    }};
    JsonDocument filter{};
    filter["current"]["temperature_2m"].set(true);
    filter["current"]["weather_code"].set(true);
    JsonDocument doc{};
    if (deserializeJson(doc, body, DeserializationOption::Filter(filter)) == DeserializationError::Code::Ok &&
        doc["current"]["temperature_2m"].is<float>() && doc["current"]["weather_code"].is<uint8_t>())
    {
        if (const std::optional<Condition> cond{getCondition(doc["current"]["weather_code"].as<uint8_t>(), codesets)};
            cond.has_value())
        {
            if constexpr (Kortlinje::device::temperature_unit == "K")
            {
                return std::pair{cond.value(),
                                 static_cast<int16_t>(lroundf(273.15F + doc["current"]["temperature_2m"].as<float>()))};
            }
            else
            {
                return std::pair{cond.value(),
                                 static_cast<int16_t>(lroundf(doc["current"]["temperature_2m"].as<float>()))};
            }
        }
    }
    return std::nullopt;
}

std::optional<std::pair<WeatherMode::Condition, int16_t>> WeatherMode::parseWttrIn(std::string_view body)
{
    static constexpr std::array<uint16_t, 1U> codesClear{113U};
    static constexpr std::array<uint16_t, 2U> codesCloudy{119U, 122U};
    static constexpr std::array<uint16_t, 1U> codesCloudyPartly{116U};
    static constexpr std::array<uint16_t, 3U> codesFog{143U, 248U, 260U};
    static constexpr std::array<uint16_t, 19U> codesRain{
        176U,
        293U,
        296U,
        299U,
        302U,
        305U,
        308U,
        311U,
        314U,
        353U,
        356U,
        359U,
        386U,
        389U,
        263U,
        266U,
        281U,
        284U,
        185U,
    };
    static constexpr std::array<uint16_t, 14U> codesSnow{
        179U, 227U, 323U, 326U, 329U, 332U, 335U, 338U, 368U, 371U, 392U, 395U, 230U, 350U};
    static constexpr std::array<uint16_t, 5U> codesThunder{200U, 386U, 389U, 392U, 395U};
    static constexpr std::array<std::pair<Condition, std::span<const uint16_t>>, 7U> codesets{{
        {Condition::CLEAR, codesClear},
        {Condition::CLOUDY, codesCloudy},
        {Condition::CLOUDY_PARTLY, codesCloudyPartly},
        {Condition::FOG, codesFog},
        {Condition::RAIN, codesRain},
        {Condition::SNOW, codesSnow},
        {Condition::THUNDER, codesThunder},
    }};
    JsonDocument filter{};
    if constexpr (Kortlinje::device::temperature_unit == "°F")
    {
        filter["current_condition"][0U]["temp_F"].set(true);
    }
    else
    {
        filter["current_condition"][0U]["temp_C"].set(true);
    }
    filter["current_condition"][0U]["weatherCode"].set(true);
    JsonDocument doc{};
    if (deserializeJson(doc, body, DeserializationOption::Filter(filter)) == DeserializationError::Code::Ok &&
        doc["current_condition"][0U][Kortlinje::device::temperature_unit == "°F" ? "temp_F" : "temp_C"]
            .is<std::string_view>() &&
        doc["current_condition"][0U]["weatherCode"].is<std::string_view>())
    {
        if (const std::optional<Condition> cond{
                getCondition(doc["current_condition"][0U]["weatherCode"].as<uint16_t>(), codesets)};
            cond.has_value())
        {
            if constexpr (Kortlinje::device::temperature_unit == "°C")
            {
                return std::pair{cond.value(), doc["current_condition"][0U]["temp_C"].as<int16_t>()};
            }
            else if constexpr (Kortlinje::device::temperature_unit == "°F")
            {
                return std::pair{cond.value(), doc["current_condition"][0U]["temp_F"].as<int16_t>()};
            }
            else
            {
                return std::pair{cond.value(),
                                 static_cast<int16_t>(273 + doc["current_condition"][0U]["temp_C"].as<int>())};
            }
        }
    }
    return std::nullopt;
}

std::optional<std::pair<WeatherMode::Condition, int16_t>> WeatherMode::parseYr(std::string_view body)
{
    static constexpr std::array<std::string_view, 6U> codesClear{
        "clearsky_day",
        "clearsky_night",
        "clearsky_polartwilight",
        "fair_day",
        "fair_night",
        "fair_polartwilight",
    };
    static constexpr std::array<std::string_view, 1U> codesCloudy{"cloudy"};
    static constexpr std::array<std::string_view, 3U> codesCloudyPartly{
        "partlycloudy_day",
        "partlycloudy_night",
        "partlycloudy_polartwilight",
    };
    static constexpr std::array<std::string_view, 1U> codesFog{"fog"};
    static constexpr std::array<std::string_view, 12U> codesRain{
        "heavyrain",
        "heavyrainshowers_day",
        "heavyrainshowers_night",
        "heavyrainshowers_polartwilight",
        "lightrain",
        "lightrainshowers_day",
        "lightrainshowers_night",
        "lightrainshowers_polartwilight",
        "rain",
        "rainshowers_day",
        "rainshowers_night",
        "rainshowers_polartwilight",
    };
    static constexpr std::array<std::string_view, 24U> codesSnow{
        "heavysleet",
        "heavysleetshowers_day",
        "heavysleetshowers_night",
        "heavysleetshowers_polartwilight",
        "heavysnow",
        "heavysnowshowers_day",
        "heavysnowshowers_night",
        "heavysnowshowers_polartwilight",
        "lightsleet",
        "lightsleetshowers_day",
        "lightsleetshowers_night",
        "lightsleetshowers_polartwilight",
        "lightsnow",
        "lightsnowshowers_day",
        "lightsnowshowers_night",
        "lightsnowshowers_polartwilight",
        "sleet",
        "sleetshowers_day",
        "sleetshowers_night",
        "sleetshowers_polartwilight",
        "snow",
        "snowshowers_day",
        "snowshowers_night",
        "snowshowers_polartwilight",
    };
    static constexpr std::array<std::string_view, 42U> codesThunder{
        "heavyrainandthunder",
        "heavyrainshowersandthunder_day",
        "heavyrainshowersandthunder_night",
        "heavyrainshowersandthunder_polartwilight",
        "heavysleetandthunder",
        "heavysleetshowersandthunder_day",
        "heavysleetshowersandthunder_night",
        "heavysleetshowersandthunder_polartwilight",
        "heavysnowandthunder",
        "heavysnowshowersandthunder_day",
        "heavysnowshowersandthunder_night",
        "heavysnowshowersandthunder_polartwilight",
        "lightrainandthunder",
        "lightrainshowersandthunder_day",
        "lightrainshowersandthunder_night",
        "lightrainshowersandthunder_polartwilight",
        "lightsleetandthunder",
        "lightsnowandthunder",
        "lightsleetshowersandthunder_day",
        "lightsleetshowersandthunder_night",
        "lightsleetshowersandthunder_polartwilight",
        "lightssleetshowersandthunder_day",
        "lightssleetshowersandthunder_night",
        "lightssleetshowersandthunder_polartwilight",
        "lightsnowshowersandthunder_day",
        "lightsnowshowersandthunder_night",
        "lightsnowshowersandthunder_polartwilight",
        "lightssnowshowersandthunder_day",
        "lightssnowshowersandthunder_night",
        "lightssnowshowersandthunder_polartwilight",
        "rainandthunder",
        "rainshowersandthunder_day",
        "rainshowersandthunder_night",
        "rainshowersandthunder_polartwilight",
        "sleetandthunder",
        "sleetshowersandthunder_day",
        "sleetshowersandthunder_night",
        "sleetshowersandthunder_polartwilight",
        "snowandthunder",
        "snowshowersandthunder_day",
        "snowshowersandthunder_night",
        "snowshowersandthunder_polartwilight",
    };
    static constexpr std::array<std::pair<Condition, std::span<const std::string_view>>, 7U> codesets{{
        {Condition::CLEAR, codesClear},
        {Condition::CLOUDY, codesCloudy},
        {Condition::CLOUDY_PARTLY, codesCloudyPartly},
        {Condition::FOG, codesFog},
        {Condition::RAIN, codesRain},
        {Condition::SNOW, codesSnow},
        {Condition::THUNDER, codesThunder},
    }};
    JsonDocument filter{};
    filter["properties"]["timeseries"][0U]["data"]["instant"]["details"]["air_temperature"].set(true);
    filter["properties"]["timeseries"][0U]["data"]["next_1_hours"]["summary"]["symbol_code"].set(true);
    JsonDocument doc{};
    if (deserializeJson(doc, body, DeserializationOption::Filter(filter)) == DeserializationError::Code::Ok &&
        doc["properties"]["timeseries"][0U]["data"]["instant"]["details"]["air_temperature"].is<float>() &&
        doc["properties"]["timeseries"][0U]["data"]["next_1_hours"]["summary"]["symbol_code"].is<std::string_view>())
    {
        if (const std::optional<Condition> cond{
                getCondition(doc["properties"]["timeseries"][0U]["data"]["next_1_hours"]["summary"]["symbol_code"]
                                 .as<std::string_view>(),
                             codesets)};
            cond.has_value())
        {
            const float celsius{
                doc["properties"]["timeseries"][0U]["data"]["instant"]["details"]["air_temperature"].as<float>()};
            if constexpr (Kortlinje::device::temperature_unit == "°C")
            {
                return std::pair{cond.value(), static_cast<int16_t>(lroundf(celsius))};
            }
            else if constexpr (Kortlinje::device::temperature_unit == "°F")
            {
                return std::pair{cond.value(), static_cast<int16_t>(lroundf(celsius * 9.F / 5.F) + 32L)};
            }
            else
            {
                return std::pair{cond.value(), static_cast<int16_t>(lroundf(273.15F + celsius))};
            }
        }
    }
    return std::nullopt;
}

constinit const std::array<WeatherMode::Provider, 3U> WeatherMode::providers{{
    {"Open-Meteo", urlsOpenMeteo, &WeatherMode::parseOpenMeteo},
    {"Wttr.in", urlsWttrIn, &WeatherMode::parseWttrIn},
    {"Yr", urlsYr, &WeatherMode::parseYr},
}};

constinit const std::array<const char *, 1U> WeatherMode::urlsOpenMeteo{
    std::define_static_string(std::string{"https://api.open-meteo.com/v1/forecast?latitude="} +
                              formatCoordinate(Kortlinje::location::latitude) +
                              "&longitude=" + formatCoordinate(Kortlinje::location::longitude) +
                              (Kortlinje::device::temperature_unit == "°F"
                                   ? "&current=temperature_2m,weather_code&temperature_unit=fahrenheit"
                                   : "&current=temperature_2m,weather_code&temperature_unit=celsius")),
};

constinit const std::array<const char *, 2U> WeatherMode::urlsWttrIn{
    std::define_static_string(std::string{"https://wttr.in/"} + formatCoordinate(Kortlinje::location::latitude) + "," +
                              formatCoordinate(Kortlinje::location::longitude) + "?format=j1"),
    std::define_static_string(std::string{"https://wttr.in/"} + formatCoordinate(Kortlinje::location::latitude) + "," +
                              formatCoordinate(Kortlinje::location::longitude) + "?format=j2"),
};

constinit const std::array<const char *, 2U> WeatherMode::urlsYr{
    std::define_static_string(std::string{"https://api.met.no/weatherapi/locationforecast/2.0/complete?lat="} +
                              formatCoordinate(Kortlinje::location::latitude) +
                              "&lon=" + formatCoordinate(Kortlinje::location::longitude)),
    std::define_static_string(std::string{"https://api.met.no/weatherapi/nowcast/2.0/complete?lat="} +
                              formatCoordinate(Kortlinje::location::latitude) +
                              "&lon=" + formatCoordinate(Kortlinje::location::longitude)),
};

void WeatherMode::setProvider(std::string_view providerName)
{
    if (const Provider *const entry{findProvider(providerName)}; entry != nullptr)
    {
        if (provider.exchange(entry, std::memory_order_acq_rel) != entry)
        {
            ConfigHandler::set(name, "provider", entry->name);
            transmit(entry->name);
        }
    }
}

void WeatherMode::transmit(std::string_view providerName)
{
    JsonDocument doc{};
    doc["provider"].set(providerName);
    JsonArray _providers{doc["providers"].to<JsonArray>()};
    for (const Provider &entry : providers)
    {
        _providers.add(entry.name);
    }
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
