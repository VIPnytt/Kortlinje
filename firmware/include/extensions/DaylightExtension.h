#pragma once

#include "handlers/SolarHandler.h"
#include "modules/ExtensionModule.h"

#include <cmath>
#include <ctime>
#include <optional>
#include <string_view>

class DaylightExtension final : public ExtensionModule
{
private:
    /** @brief Fixed evaluation interval in milliseconds. */
    static constexpr uint32_t interval{60'000UL};
    /** @brief Interval in milliseconds for polling the clock while it is not yet synchronised. */
    static constexpr uint32_t clockPollInterval{1'000UL};
    /** @brief 2026-01-01T00:00:00Z; earlier system time is treated as not synchronised. */
    static constexpr time_t validEpoch{1'767'225'600LL};

    static inline volatile bool evaluateNow{true};

    static inline bool enabled{false};
    static inline float latitude{0.F};
    static inline float longitude{0.F};
    /** @brief Thresholds are built-in constants; only the two levels are configurable. */
    static inline SolarHandler::Profile profile{};

    static inline bool dirty{true};
    static inline bool paused{false};
    static inline bool ready{false};
    static inline bool timeValid{false};
    static inline float elevation{NAN};
    static inline std::optional<SolarHandler::Phase> pausePhase{};
    static inline std::optional<SolarHandler::Phase> phase{};
    /** @brief Applied level (1–8), or 0 when there is none and the next evaluation must skip hysteresis. */
    static inline uint8_t target{0U};
    /** @brief Level reported to clients; while paused, the level that will be applied once resumed. */
    static inline uint8_t reported{0U};
    static inline uint32_t seenRevision{0UL};
    static inline uint32_t lastRun{0UL};
    static inline uint32_t lastClockPoll{0UL};

    static void evaluate();
    static void reset();
    static void resume();
    static void setEnabled(bool enable);
    static void transmit();

public:
    static constexpr std::string_view name{"Daylight"};

    explicit DaylightExtension() : ExtensionModule(name) {};

    void begin() override;
    void handle() override;
    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
    void onReceive(JsonObjectConst payload, std::string_view source) override;

    /** @brief Requests an immediate re-evaluation, e.g. after waking from sleep. */
    static void refresh();
};
