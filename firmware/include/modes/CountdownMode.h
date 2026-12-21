#pragma once

#include "extensions/AlarmExtension.h"
#include "modules/ModeModule.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <ctime>
#include <pico/time.h>
#include <string_view>

class CountdownMode final : public ModeModule
{
private:
    static constexpr std::array<uint32_t, 1U> pattern{
        AlarmExtension::tone(0b1U << 13U, 0b1U << 26U),
    };

    bool beeping{false};
    volatile bool tick{true};
    bool timerRunning{false};

    uint8_t blink{0U};
    uint8_t minutes{0U};
    uint8_t seconds{60U};

    static inline std::atomic<bool> active{false};
    static inline std::atomic<time_t> epoch{0};

    void startTimer();
    void transmit();

    [[nodiscard]] static bool onTimer(repeating_timer *rt);

public:
    static constexpr std::string_view name{"Countdown"};

    explicit CountdownMode() : ModeModule(name) {};
    ~CountdownMode() override;

    void begin() override;
    void handle() override;

    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
    void onReceive(JsonObjectConst payload, std::string_view source) override;
};
