#include "handlers/SolarHandler.h"

#include <algorithm>
#include <cmath>
#include <numbers>

static constexpr double toRadians{std::numbers::pi / 180.0};
static constexpr double toDegrees{180.0 / std::numbers::pi};

/** @brief Wraps an angle in degrees into the range [0, 360). */
static double normalize(double degrees)
{
    const double wrapped{std::fmod(degrees, 360.0)};
    return wrapped < 0.0 ? wrapped + 360.0 : wrapped;
}

/**
 * NOAA / Meeus low precision solar position, accurate to roughly 0.01° for the current century.
 *
 * Calculated in double precision: the sidereal time term reaches ~10⁶ degrees, where single precision would lose
 * about 0.1° of resolution.
 */
float SolarHandler::elevation(time_t utc, float latitude, float longitude)
{
    // Days since J2000.0 (JD 2451545.0); the Unix epoch is JD 2440587.5.
    const double days{(static_cast<double>(utc) / 86'400.0) + (2'440'587.5 - 2'451'545.0)};
    const double meanLongitude{normalize(280.460 + (0.9856474 * days))};
    const double meanAnomaly{normalize(357.528 + (0.9856003 * days)) * toRadians};
    const double eclipticLongitude{
        normalize(meanLongitude + (1.915 * std::sin(meanAnomaly)) + (0.020 * std::sin(2.0 * meanAnomaly))) * toRadians};
    const double obliquity{(23.439 - (0.0000004 * days)) * toRadians};
    const double declination{std::asin(std::sin(obliquity) * std::sin(eclipticLongitude))};
    const double rightAscension{
        std::atan2(std::cos(obliquity) * std::sin(eclipticLongitude), std::cos(eclipticLongitude))};
    const double siderealTime{normalize(280.46061837 + (360.98564736629 * days) + static_cast<double>(longitude)) *
                              toRadians};
    const double hourAngle{siderealTime - rightAscension};
    const double phi{static_cast<double>(latitude) * toRadians};
    const double sine{(std::sin(phi) * std::sin(declination)) +
                      (std::cos(phi) * std::cos(declination) * std::cos(hourAngle))};
    return static_cast<float>(std::asin(std::clamp(sine, -1.0, 1.0)) * toDegrees);
}

SolarHandler::Phase SolarHandler::phase(float elevation, const Profile &profile)
{
    if (elevation <= profile.nightElevation)
    {
        return Phase::NIGHT;
    }
    if (elevation >= profile.dayElevation)
    {
        return Phase::DAY;
    }
    return Phase::TWILIGHT;
}

uint8_t SolarHandler::level(float elevation, const Profile &profile)
{
    constexpr auto levels{static_cast<uint8_t>(duty.size())};
    const uint8_t night{std::clamp<uint8_t>(profile.nightLevel, 1U, levels)};
    const uint8_t day{std::clamp<uint8_t>(profile.dayLevel, night, levels)};
    if (elevation <= profile.nightElevation)
    {
        return night;
    }
    if (elevation >= profile.dayElevation)
    {
        return day;
    }
    const float fraction{(elevation - profile.nightElevation) / (profile.dayElevation - profile.nightElevation)};
    const auto nightDuty{static_cast<float>(duty[night - 1U])};
    const float target{nightDuty + ((static_cast<float>(duty[day - 1U]) - nightDuty) * fraction)};
    uint8_t best{night};
    float bestDistance{std::fabs(nightDuty - target)};
    for (uint8_t candidate{static_cast<uint8_t>(night + 1U)}; candidate <= day; ++candidate)
    {
        // Strictly less: on a tie the lower level wins.
        const float distance{std::fabs(static_cast<float>(duty[candidate - 1U]) - target)};
        if (distance < bestDistance)
        {
            best = candidate;
            bestDistance = distance;
        }
    }
    return best;
}

/**
 * level() is monotonically non-decreasing in elevation, so hysteresis is applied by evaluating the level at an
 * elevation shifted back towards the current level.
 */
uint8_t SolarHandler::levelWithHysteresis(float elevation, const Profile &profile, uint8_t current)
{
    const uint8_t raw{level(elevation, profile)};
    if (current == 0U || raw == current)
    {
        return raw;
    }
    if (raw > current)
    {
        const uint8_t candidate{level(elevation - hysteresis, profile)};
        return candidate > current ? candidate : current;
    }
    const uint8_t candidate{level(elevation + hysteresis, profile)};
    return candidate < current ? candidate : current;
}

const char *SolarHandler::phaseName(Phase phase)
{
    switch (phase)
    {
    case Phase::NIGHT:
        return "night";
    case Phase::TWILIGHT:
        return "twilight";
    case Phase::DAY:
        return "day";
    }
    return "";
}
