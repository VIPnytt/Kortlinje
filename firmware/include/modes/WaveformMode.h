#pragma once

#include "modules/ModeModule.h"
#include "services/DisplayService.h"

#include <array>
#include <numbers>
#include <pico/time.h>
#include <string_view>

class WaveformMode final : public ModeModule
{
private:
    static constexpr float centerY{Display::grid::maxY / 2.F};
    static constexpr float ampDrift{centerY * 2.5e-1F};
    static constexpr float baseAmp{centerY * 6.4e-1F};
    static constexpr float baseFreq{2.1e-1F};
    static constexpr float freqDrift{7.e-2F};
    static constexpr float twoPi{static_cast<float>(std::numbers::pi * 2.)};

    volatile bool tick{false};

    uint8_t head{0U};

    float ampPhase{0.F};
    float freqPhase{0.F};
    float wavePhase{0.F};

    std::array<uint8_t, Display::grid::columns> history{};

    [[nodiscard]] static bool onTimer(repeating_timer *rt);

    [[nodiscard]] static float wrapPhase(float phase);

public:
    static constexpr std::string_view name{"Waveform"};

    explicit WaveformMode() : ModeModule(name) {};

    void begin() override;
    void handle() override;
};
