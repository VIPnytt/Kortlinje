#include "extensions/DaylightExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/secrets.h"
#include "extensions/MqttExtension.h"
#include "handlers/ConfigHandler.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <ArduinoJson.h>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <meta>
#include <string>

/** @brief Parses a compile-time coordinate string, falling back to 0 when it is not a number. */
static float parseCoordinate(std::string_view text)
{
    const std::string terminated{text};
    char *end{nullptr};
    const float value{std::strtof(terminated.c_str(), &end)};
    return end != terminated.c_str() && std::isfinite(value) ? value : 0.F;
}

/**
 * @brief Reads an optional brightness level (1–8) into a candidate value. Integral floats such as 3.0 are accepted.
 *
 * @return false if the field is present but invalid.
 */
static bool readLevel(JsonObjectConst payload, const char *key, uint8_t &out)
{
    const JsonVariantConst variant{payload[key]};
    if (variant.isNull())
    {
        return true;
    }
    if (!variant.is<float>())
    {
        return false;
    }
    const auto value{variant.as<float>()};
    if (!std::isfinite(value) || value != std::floor(value) || value < 1.F ||
        value > static_cast<float>(SolarHandler::duty.size()))
    {
        return false;
    }
    out = static_cast<uint8_t>(value);
    return true;
}

static bool isValidLevel(uint8_t level) { return level >= 1U && level <= SolarHandler::duty.size(); }

/** @brief Whether the display brightness differs from the level this extension last applied. */
bool DaylightExtension::isOverridden()
{
    return enabled && target != 0U && static_cast<uint8_t>(DisplayService::getBrightness()) + 1U != target;
}

void DaylightExtension::begin()
{
    latitude = parseCoordinate(Kortlinje::weather::latitude);
    longitude = parseCoordinate(Kortlinje::weather::longitude);
    ConfigHandler::get(name, "night_brightness", profile.nightLevel);
    ConfigHandler::get(name, "day_brightness", profile.dayLevel);
    if (!isValidLevel(profile.nightLevel) || !isValidLevel(profile.dayLevel) || profile.dayLevel < profile.nightLevel)
    {
        profile.nightLevel = SolarHandler::defaultNightLevel;
        profile.dayLevel = SolarHandler::defaultDayLevel;
    }
    ConfigHandler::get(name, "enabled", enabled);
    if (enabled)
    {
        tick = true;
        alarmId = add_alarm_in_ms(interval, &onAlarm, nullptr, true);
    }
}

void DaylightExtension::handle()
{
    if (tick)
    {
        tick = false;
        if (enabled)
        {
            evaluate();
        }
    }
    if (pending)
    {
        pending = false;
        transmit();
    }
}

void DaylightExtension::cancelAlarm()
{
    const alarm_id_t _alarmId{alarmId};
    if (_alarmId > 0)
    {
        alarmId = 0;
        cancel_alarm(_alarmId);
    }
}

void DaylightExtension::evaluate()
{
    // A manual change made earlier in this loop iteration may not have been transmitted yet; don't overwrite it.
    if (isOverridden())
    {
        setEnabled(false, false);
        return;
    }
    elevation = SolarHandler::elevation(time(nullptr), latitude, longitude);
    const SolarHandler::Phase current{SolarHandler::phase(elevation, profile)};
    const uint8_t next{SolarHandler::levelWithHysteresis(elevation, profile, target)};
    if (!phase.has_value() || *phase != current || next != target)
    {
        pending = true;
    }
    phase = current;
    target = next;
    DisplayService::applyBrightness(static_cast<DisplayService::Brightness>(target - 1U));
}

int64_t __time_critical_func(DaylightExtension::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    static_cast<void>(user_data);
    tick = true;
    return static_cast<int64_t>(interval) * 1'000LL;
}

/**
 * @brief Adds the Home Assistant switch for daylight brightness. Settings are intentionally not exposed.
 *
 * @param discovery JSON document receiving the discovery configuration.
 * @param unique Prefix used to generate unique entity identifiers.
 */
void DaylightExtension::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    constexpr std::string_view id{std::define_static_string(std::string{name} + "_enabled")};
    JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
    component[HomeAssistant::Abbreviations::command_template].set(R"({"enabled":{{value}}})");
    component[HomeAssistant::Abbreviations::command_topic].set(
        std::define_static_string(std::string{stateTopic} + "/set"));
    component[HomeAssistant::Abbreviations::icon].set("mdi:weather-sunset");
    component[HomeAssistant::Abbreviations::name].set(name);
    component[HomeAssistant::Abbreviations::payload_off].set("false");
    component[HomeAssistant::Abbreviations::payload_on].set("true");
    component[HomeAssistant::Abbreviations::platform].set("switch");
    component[HomeAssistant::Abbreviations::state_off].set("False");
    component[HomeAssistant::Abbreviations::state_on].set("True");
    component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
    component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
    component[HomeAssistant::Abbreviations::value_template].set("{{value_json.enabled}}");
}

/**
 * @brief Applies `enabled`, `night_brightness` and `day_brightness`. Rejected fields re-transmit the current state.
 *
 * @param payload JSON object with any of the accepted keys.
 * @param source Origin of the payload (unused).
 */
void DaylightExtension::onReceive(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(source);
    bool valid{true};
    uint8_t nightLevel{profile.nightLevel};
    uint8_t dayLevel{profile.dayLevel};
    valid &= readLevel(payload, "night_brightness", nightLevel);
    valid &= readLevel(payload, "day_brightness", dayLevel);
    if (dayLevel < nightLevel)
    {
        nightLevel = profile.nightLevel;
        dayLevel = profile.dayLevel;
        valid = false;
    }
    bool changed{false};
    if (nightLevel != profile.nightLevel)
    {
        profile.nightLevel = nightLevel;
        ConfigHandler::set(name, "night_brightness", profile.nightLevel);
        changed = true;
    }
    if (dayLevel != profile.dayLevel)
    {
        profile.dayLevel = dayLevel;
        ConfigHandler::set(name, "day_brightness", profile.dayLevel);
        changed = true;
    }
    if (changed)
    {
        pending = true;
        if (enabled)
        {
            // Apply the new levels right away, without hysteresis against the old ones.
            target = 0U;
            tick = true;
        }
    }
    if (payload["enabled"].is<bool>())
    {
        setEnabled(payload["enabled"].as<bool>(), true);
    }
    if (!valid)
    {
        pending = true;
    }
}

/**
 * @brief Disables daylight brightness when the display brightness is changed by anything other than this extension.
 *
 * @param payload Transmitted state.
 * @param source Module that transmitted the state.
 */
void DaylightExtension::onTransmit(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(payload);
    // Compare the current brightness rather than the payload, which may be a stale queued update.
    if (source == DisplayService::name && isOverridden())
    {
        setEnabled(false, false);
    }
}

/**
 * @brief Enables or disables daylight brightness.
 *
 * @param enable New state.
 * @param restore Whether to restore the manual brightness when disabling. False after a manual change, so the
 * user's new value is kept.
 */
void DaylightExtension::setEnabled(bool enable, bool restore)
{
    if (enable == enabled)
    {
        return;
    }
    enabled = enable;
    ConfigHandler::set(name, "enabled", enabled);
    cancelAlarm();
    elevation = NAN;
    phase.reset();
    target = 0U;
    if (enabled)
    {
        tick = true;
        alarmId = add_alarm_in_ms(interval, &onAlarm, nullptr, true);
    }
    else if (restore)
    {
        DisplayService::restoreBrightness();
    }
    pending = true;
}

void DaylightExtension::transmit()
{
    JsonDocument doc{};
    doc["enabled"].set(enabled);
    doc["night_brightness"].set(profile.nightLevel);
    doc["day_brightness"].set(profile.dayLevel);
    if (enabled && phase.has_value())
    {
        doc["elevation"].set(std::round(elevation * 10.F) / 10.F);
        doc["phase"].set(SolarHandler::phaseName(*phase));
        doc["target"].set(target);
    }
    else
    {
        doc["elevation"].set(nullptr);
        doc["phase"].set(nullptr);
        doc["target"].set(nullptr);
    }
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
