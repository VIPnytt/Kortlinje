#pragma once

#include "handlers/SolarHandler.h"
#include "modules/ExtensionModule.h"

#include <cmath>
#include <optional>
#include <pico/time.h>
#include <string_view>

class DaylightExtension final : public ExtensionModule
{
private:
    /** @brief Fixed evaluation interval in milliseconds. */
    static constexpr uint32_t interval{60'000UL};

    static inline volatile bool tick{false};

    static inline volatile alarm_id_t alarmId{0};

    static inline bool enabled{false};
    static inline bool pending{true};
    static inline float latitude{0.F};
    static inline float longitude{0.F};
    /** @brief Thresholds are built-in constants; only the two levels are configurable. */
    static inline SolarHandler::Profile profile{};

    static inline float elevation{NAN};
    static inline std::optional<SolarHandler::Phase> phase{};
    /** @brief Applied level (1–8), or 0 when none has been applied yet. */
    static inline uint8_t target{0U};

    static void cancelAlarm();
    static void evaluate();
    static void setEnabled(bool enable, bool restore);
    static void transmit();

    [[nodiscard]] static bool isOverridden();

    [[nodiscard]] static int64_t onAlarm(alarm_id_t id, void *user_data);

public:
    static constexpr std::string_view name{"Daylight"};

    explicit DaylightExtension() : ExtensionModule(name) {};

    void begin() override;
    void handle() override;
    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
    void onReceive(JsonObjectConst payload, std::string_view source) override;
    void onTransmit(JsonObjectConst payload, std::string_view source) override;
};
