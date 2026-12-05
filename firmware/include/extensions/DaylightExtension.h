#pragma once

#include "modules/ExtensionModule.h"

#include <array>
#include <cstdint>
#include <pico/time.h>
#include <string_view>

class DaylightExtension final : public ExtensionModule
{
private:
    /** @brief Duty cycle numerators (n/16), index 0–7 corresponds to brightness level 1–8. */
    static constexpr std::array<uint8_t, 8U> duty{1U, 2U, 4U, 10U, 11U, 12U, 13U, 14U};

    /** @brief Elevation offset (degrees) the sun must pass a level boundary by before switching level. */
    static constexpr float hysteresis{.5F};
    /** @brief Built-in night threshold (degrees): civil twilight. */
    static constexpr float nightElevation{-6.F};
    /** @brief Built-in day threshold (degrees). */
    static constexpr float dayElevation{6.F};

    static inline bool enabled{false};
    static inline bool pending{true};
    static inline volatile bool tick{false};

    /** @brief Applied level (1–8), or 0 when none has been applied yet. */
    static inline uint8_t target{0U};

    static inline repeating_timer_t timer{};

    static void evaluate();
    static void setEnabled(bool enable);
    static void startTimer();
    static void stopTimer();
    static void transmit();

    [[nodiscard]] static bool isOverridden();
    [[nodiscard]] static bool onTimer(repeating_timer_t *rt);

    [[nodiscard]] static uint8_t level(float _elevation);

    [[nodiscard]] static float elevation();

    [[nodiscard]] static double normalize(double degrees);

public:
    static constexpr std::string_view name{"Daylight"};

    explicit DaylightExtension() : ExtensionModule(name) {};

    void begin() override;
    void handle() override;
    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
    void onReceive(JsonObjectConst payload, std::string_view source) override;
    void onTransmit(JsonObjectConst payload, std::string_view source) override;
};
