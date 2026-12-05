#include "extensions/DaylightExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/secrets.h"
#include "extensions/MqttExtension.h"
#include "handlers/ConfigHandler.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <meta>
#include <numbers>
#include <string>

void DaylightExtension::begin()
{
    ConfigHandler::get(name, "enabled", enabled);
    if (enabled)
    {
        startTimer();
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
    else if (pending)
    {
        pending = false;
        transmit();
    }
}

/**
 * @brief Calculates the geometric solar elevation (degrees), without atmospheric refraction.
 *
 * NOAA / Meeus low precision solar position, accurate to roughly 0.01° for the current century.
 * Calculated in double precision: the sidereal time term reaches ~10⁶ degrees, where single precision would lose
 * about 0.1° of resolution.
 */
float DaylightExtension::elevation()
{
    constexpr double toRadians{std::numbers::pi / 180.0};
    // Days since J2000.0 (JD 2451545.0); the Unix epoch is JD 2440587.5.
    const double days{(static_cast<double>(time(nullptr)) / 86'400.0) + (2'440'587.5 - 2'451'545.0)};
    const double meanLongitude{normalize(280.460 + (0.9856474 * days))};
    const double meanAnomaly{normalize(357.528 + (0.9856003 * days)) * toRadians};
    const double eclipticLongitude{
        normalize(meanLongitude + (1.915 * std::sin(meanAnomaly)) + (0.020 * std::sin(2.0 * meanAnomaly))) * toRadians};
    const double obliquity{(23.439 - (0.0000004 * days)) * toRadians};
    const double declination{std::asin(std::sin(obliquity) * std::sin(eclipticLongitude))};
    const double rightAscension{
        std::atan2(std::cos(obliquity) * std::sin(eclipticLongitude), std::cos(eclipticLongitude))};
    const double siderealTime{
        normalize(280.46061837 + (360.98564736629 * days) + static_cast<double>(Kortlinje::location::longitude)) *
        toRadians};
    const double hourAngle{siderealTime - rightAscension};
    const double phi{static_cast<double>(Kortlinje::location::latitude) * toRadians};
    const double sine{(std::sin(phi) * std::sin(declination)) +
                      (std::cos(phi) * std::cos(declination) * std::cos(hourAngle))};
    return static_cast<float>(std::asin(std::clamp(sine, -1.0, 1.0)) * (180.0 / std::numbers::pi));
}

void DaylightExtension::evaluate()
{
    // A manual change made earlier in this loop iteration may not have been transmitted yet; don't overwrite it.
    if (isOverridden())
    {
        setEnabled(false);
        return;
    }
    const float currentElevation{elevation()};
    const uint8_t raw{level(currentElevation)};
    if (target == 0U)
    {
        target = raw;
    }
    else if (raw > target)
    {
        target = std::max(target, level(currentElevation - hysteresis));
    }
    else if (raw < target)
    {
        target = std::min(target, level(currentElevation + hysteresis));
    }
    DisplayService::setBrightness(static_cast<DisplayService::Brightness>(target - 1U), false);
}

/** @brief Whether the display brightness differs from the level this extension last applied. */
bool DaylightExtension::isOverridden()
{
    return enabled && target != 0U && static_cast<uint8_t>(DisplayService::getBrightness()) + 1U != target;
}

/** @brief Brightness level (1–8) for an elevation, interpolated by duty cycle, without hysteresis. */
uint8_t DaylightExtension::level(float _elevation)
{
    if (_elevation <= nightElevation)
    {
        return 1U;
    }
    if (_elevation >= dayElevation)
    {
        return static_cast<uint8_t>(duty.size());
    }
    const float fraction{(_elevation - nightElevation) / (dayElevation - nightElevation)};
    const float targetDuty{static_cast<float>(duty.front()) +
                           (static_cast<float>(duty.back() - duty.front()) * fraction)};
    uint8_t best{0U};
    float bestDistance{std::fabs(static_cast<float>(duty[0U]) - targetDuty)};
    for (uint8_t idx{1U}; idx < duty.size(); ++idx)
    {
        // Strictly less: on a tie the lower level wins.
        const float distance{std::fabs(static_cast<float>(duty[idx]) - targetDuty)};
        if (distance < bestDistance)
        {
            best = idx;
            bestDistance = distance;
        }
    }
    return best + 1U;
}

/** @brief Wraps an angle in degrees into the range [0, 360). */
double DaylightExtension::normalize(double degrees)
{
    const double wrapped{std::fmod(degrees, 360.0)};
    return wrapped < 0.0 ? wrapped + 360.0 : wrapped;
}

/**
 * @brief Adds the Home Assistant switch for daylight brightness.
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
 * @brief Applies `enabled` state updates.
 *
 * @param payload JSON object containing `enabled`.
 * @param source Origin of the payload (unused).
 */
void DaylightExtension::onReceive(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(source);
    if (payload["enabled"].is<bool>())
    {
        setEnabled(payload["enabled"].as<bool>());
    }
}

bool __time_critical_func(DaylightExtension::onTimer)(repeating_timer_t *rt)
{
    static_cast<void>(rt);
    tick = true;
    return true;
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
        setEnabled(false);
    }
}

/**
 * @brief Enables or disables daylight brightness.
 *
 * @param enable New state.
 */
void DaylightExtension::setEnabled(bool enable)
{
    if (enable == enabled)
    {
        return;
    }
    enabled = enable;
    ConfigHandler::set(name, "enabled", enabled);
    target = 0U;
    enabled ? startTimer() : stopTimer();
    pending = true;
}

void DaylightExtension::startTimer()
{
    stopTimer();
    tick = true;
    add_repeating_timer_us(-static_cast<int64_t>(0b1U << 27U), &onTimer, nullptr, &timer);
}

void DaylightExtension::stopTimer()
{
    cancel_repeating_timer(&timer);
    tick = false;
}

void DaylightExtension::transmit()
{
    JsonDocument doc{};
    doc["enabled"].set(enabled);
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
