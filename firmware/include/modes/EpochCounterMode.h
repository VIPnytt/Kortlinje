#pragma once

#include "modules/ModeModule.h"

#include <pico/time.h>

class EpochCounterMode final : public ModeModule
{
private:
    volatile bool tick{false};

    [[nodiscard]] static bool onTimer(repeating_timer *rt);

public:
    static constexpr std::string_view name{"Epoch counter"};

    explicit EpochCounterMode() : ModeModule(name) {};

    void begin() override;
    void handle() override;
};
