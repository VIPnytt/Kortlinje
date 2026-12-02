#pragma once

#include "modules/HandlerModule.h"

#include <array>
#include <cstdint>
#include <ctime>

class SolarHandler final : public HandlerModule
{
public:
    /** @brief Duty cycle numerators (n/16), index 0–7 corresponds to brightness level 1–8. */
    static constexpr std::array<uint8_t, 8U> duty{1U, 2U, 4U, 10U, 11U, 12U, 13U, 14U};

    /** @brief Elevation offset (degrees) the sun must pass a level boundary by before switching level. */
    static constexpr float hysteresis{.5F};

    /** @brief Built-in night threshold (degrees): civil twilight. */
    static constexpr float nightElevation{-6.F};
    /** @brief Built-in day threshold (degrees). */
    static constexpr float dayElevation{6.F};

    static constexpr uint8_t defaultNightLevel{1U};
    static constexpr uint8_t defaultDayLevel{static_cast<uint8_t>(duty.size())};

    enum class Phase : uint8_t
    {
        NIGHT,
        TWILIGHT,
        DAY,
    };

    struct Profile
    {
        float nightElevation{SolarHandler::nightElevation};
        float dayElevation{SolarHandler::dayElevation};
        uint8_t nightLevel{defaultNightLevel};
        uint8_t dayLevel{defaultDayLevel};
    };

    /**
     * @brief Calculates the geometric solar elevation, without atmospheric refraction.
     *
     * @param utc Unix time in seconds.
     * @param latitude Latitude in degrees, north positive.
     * @param longitude Longitude in degrees, east positive.
     * @return Solar elevation in degrees.
     */
    [[nodiscard]] static float elevation(time_t utc, float latitude, float longitude);

    /** @brief Classifies an elevation into night, twilight or day. */
    [[nodiscard]] static Phase phase(float elevation, const Profile &profile);

    /** @brief Brightness level (1–8) for an elevation, interpolated by duty cycle, without hysteresis. */
    [[nodiscard]] static uint8_t level(float elevation, const Profile &profile);

    /**
     * @brief Brightness level (1–8) for an elevation, with hysteresis relative to the current level.
     *
     * @param current Currently applied level, or 0 when there is none.
     */
    [[nodiscard]] static uint8_t levelWithHysteresis(float elevation, const Profile &profile, uint8_t current);

    [[nodiscard]] static const char *phaseName(Phase phase);
};
