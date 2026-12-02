#include "extensions/DaylightExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/secrets.h"
#include "extensions/MqttExtension.h"
#include "handlers/ConfigHandler.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <cmath>
#include <cstdlib>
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
 * @brief Reads an optional coordinate into a candidate value.
 *
 * @return false if the field is present but has the wrong type, is not finite or is out of range.
 */
static bool readCoordinate(JsonObjectConst payload, const char *key, float limit, float &out)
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
    if (!std::isfinite(value) || value < -limit || value > limit)
    {
        return false;
    }
    out = value;
    return true;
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

void DaylightExtension::begin()
{
    ConfigHandler::get(name, "enabled", enabled);
    ConfigHandler::get(name, "night_brightness", profile.nightLevel);
    ConfigHandler::get(name, "day_brightness", profile.dayLevel);
    if (!isValidLevel(profile.nightLevel) || !isValidLevel(profile.dayLevel) || profile.dayLevel < profile.nightLevel)
    {
        profile.nightLevel = SolarHandler::defaultNightLevel;
        profile.dayLevel = SolarHandler::defaultDayLevel;
    }
    if (!ConfigHandler::get(name, "latitude", latitude))
    {
        latitude = parseCoordinate(Kortlinje::weather::latitude);
    }
    if (!ConfigHandler::get(name, "longitude", longitude))
    {
        longitude = parseCoordinate(Kortlinje::weather::longitude);
    }
    seenRevision = DisplayService::getManualRevision();
}

void DaylightExtension::handle()
{
    // DisplayService initialises on core 1; wait until its brightness state is loaded.
    if (!DisplayService::isInitialized())
    {
        return;
    }
    const uint32_t revision{DisplayService::getManualRevision()};
    if (revision != seenRevision)
    {
        seenRevision = revision;
        if (enabled && !paused)
        {
            // Manual adjustment: hold it until the next phase change.
            paused = true;
            pausePhase = phase;
            target = 0U;
            dirty = true;
        }
    }
    if (enabled)
    {
        const uint32_t now{millis()};
        if (!timeValid && now - lastClockPoll >= clockPollInterval)
        {
            lastClockPoll = now;
            if (time(nullptr) >= validEpoch)
            {
                evaluateNow = true;
            }
        }
        if (evaluateNow || now - lastRun >= interval)
        {
            evaluateNow = false;
            lastRun = now;
            evaluate();
        }
    }
    if (dirty)
    {
        transmit();
    }
}

void DaylightExtension::evaluate()
{
    const time_t now{time(nullptr)};
    timeValid = now >= validEpoch;
    const bool locationValid{latitude != 0.F || longitude != 0.F};
    if (!timeValid || !locationValid)
    {
        // Not ready: leave the brightness untouched.
        if (ready)
        {
            dirty = true;
        }
        ready = false;
        elevation = NAN;
        phase.reset();
        target = 0U;
        reported = 0U;
        return;
    }
    if (!ready)
    {
        ready = true;
        dirty = true;
    }
    elevation = SolarHandler::elevation(now, latitude, longitude);
    const SolarHandler::Phase current{SolarHandler::phase(elevation, profile)};
    if (paused)
    {
        if (!pausePhase.has_value())
        {
            pausePhase = current;
        }
        else if (*pausePhase != current)
        {
            paused = false;
            pausePhase.reset();
            target = 0U;
            dirty = true;
        }
    }
    uint8_t next{0U};
    if (paused)
    {
        next = SolarHandler::level(elevation, profile);
    }
    else
    {
        target = SolarHandler::levelWithHysteresis(elevation, profile, target);
        DisplayService::applyBrightness(static_cast<DisplayService::Brightness>(target - 1U));
        next = target;
    }
    if (!phase.has_value() || *phase != current || next != reported)
    {
        dirty = true;
    }
    phase = current;
    reported = next;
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
 * @brief Applies settings and commands. Invalid fields are ignored; any rejection re-transmits the current state.
 *
 * @param payload JSON object with any of `enabled`, `night_brightness`, `day_brightness`, `latitude`, `longitude`
 * and `resume`.
 * @param source Origin of the payload (unused).
 */
void DaylightExtension::onReceive(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(source);
    bool valid{true};
    float nextLatitude{latitude};
    float nextLongitude{longitude};
    uint8_t nightLevel{profile.nightLevel};
    uint8_t dayLevel{profile.dayLevel};
    valid &= readCoordinate(payload, "latitude", 90.F, nextLatitude);
    valid &= readCoordinate(payload, "longitude", 180.F, nextLongitude);
    valid &= readLevel(payload, "night_brightness", nightLevel);
    valid &= readLevel(payload, "day_brightness", dayLevel);
    if (dayLevel < nightLevel)
    {
        nightLevel = profile.nightLevel;
        dayLevel = profile.dayLevel;
        valid = false;
    }
    bool changed{false};
    if (nextLatitude != latitude)
    {
        latitude = nextLatitude;
        ConfigHandler::set(name, "latitude", latitude);
        changed = true;
    }
    if (nextLongitude != longitude)
    {
        longitude = nextLongitude;
        ConfigHandler::set(name, "longitude", longitude);
        changed = true;
    }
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
        // Re-evaluate without hysteresis against the new settings.
        target = 0U;
        evaluateNow = true;
        dirty = true;
    }
    if (payload["enabled"].is<bool>())
    {
        setEnabled(payload["enabled"].as<bool>());
    }
    else if (!payload["enabled"].isNull())
    {
        valid = false;
    }
    if (payload["resume"].is<bool>() && payload["resume"].as<bool>())
    {
        resume();
    }
    if (!valid)
    {
        dirty = true;
    }
}

void DaylightExtension::refresh() { evaluateNow = true; }

/** @brief Clears all runtime state derived from evaluation. */
void DaylightExtension::reset()
{
    paused = false;
    pausePhase.reset();
    ready = false;
    timeValid = false;
    elevation = NAN;
    phase.reset();
    target = 0U;
    reported = 0U;
}

void DaylightExtension::resume()
{
    if (enabled && paused)
    {
        paused = false;
        pausePhase.reset();
        target = 0U;
        evaluateNow = true;
        dirty = true;
    }
}

void DaylightExtension::setEnabled(bool enable)
{
    if (enable == enabled)
    {
        return;
    }
    enabled = enable;
    ConfigHandler::set(name, "enabled", enabled);
    reset();
    if (enabled)
    {
        seenRevision = DisplayService::getManualRevision();
        evaluateNow = true;
    }
    else
    {
        DisplayService::restoreBrightness();
    }
    dirty = true;
}

void DaylightExtension::transmit()
{
    dirty = false;
    JsonDocument doc{};
    doc["enabled"].set(enabled);
    doc["night_brightness"].set(profile.nightLevel);
    doc["day_brightness"].set(profile.dayLevel);
    doc["latitude"].set(latitude);
    doc["longitude"].set(longitude);
    if (ready)
    {
        doc["elevation"].set(std::round(elevation * 10.F) / 10.F);
        doc["phase"].set(SolarHandler::phaseName(phase.value_or(SolarHandler::Phase::NIGHT)));
        doc["target"].set(reported);
    }
    else
    {
        doc["elevation"].set(nullptr);
        doc["phase"].set(nullptr);
        doc["target"].set(nullptr);
    }
    doc["paused"].set(paused);
    doc["ready"].set(ready);
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
