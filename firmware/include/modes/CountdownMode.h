#pragma once

#include "modules/ModeModule.h"

#include <chrono>
#include <cstdint>
#include <pico/time.h>
#include <string_view>

class CountdownMode final : public ModeModule
{
private:
    bool beeping{false};
    volatile bool tick{true};
    bool timerRunning{false};

    uint8_t blink{0U};
    uint8_t minutes{0U};
    uint8_t seconds{0U};

    repeating_timer timer{};

    static inline volatile std::chrono::system_clock::rep epoch{};

    void startTimer();
    void stopTimer();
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
