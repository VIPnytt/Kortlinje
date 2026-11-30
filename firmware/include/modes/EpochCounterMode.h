#pragma once

#include "modules/ModeModule.h"

#include <pico/time.h>

class EpochCounterMode final : public ModeModule
{
private:
    volatile bool tick{false};

    repeating_timer timer{};

    [[nodiscard]] static bool onTimer(repeating_timer *timer_data);

public:
    static constexpr std::string_view name{"Epoch counter"};

    explicit EpochCounterMode() : ModeModule(name) {};
    ~EpochCounterMode() override;

    void begin() override;
    void handle() override;
};
