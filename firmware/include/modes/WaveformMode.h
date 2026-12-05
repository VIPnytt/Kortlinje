#pragma once

#include "modules/ModeModule.h"
#include "services/DisplayService.h"

#include <numbers>
#include <pico/time.h>
#include <string_view>

class WaveformMode final : public ModeModule
{
private:
    static constexpr float centerY{Display::grid::maxY / 2.F};
    static constexpr float ampDrift{centerY * .28F};
    static constexpr float baseAmp{centerY * .72F};
    static constexpr float baseFreq{.26F};
    static constexpr float freqDrift{.10F};
    static constexpr float twoPi{static_cast<float>(std::numbers::pi * 2.0)};

    volatile bool tick{false};

    float ampPhase{0.F};
    float freqPhase{0.F};
    float wavePhase{0.F};

    void renderColumn(uint8_t x);

    [[nodiscard]] static bool onTimer(repeating_timer *rt);

    [[nodiscard]] static float wrapPhase(float phase);

public:
    static constexpr std::string_view name{"Waveform"};

    explicit WaveformMode() : ModeModule(name) {};

    void begin() override;
    void handle() override;
};
