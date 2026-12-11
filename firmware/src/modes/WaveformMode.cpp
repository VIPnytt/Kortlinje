#include "modes/WaveformMode.h"

#include "services/ModesService.h"

#include <algorithm>
#include <cmath>

void WaveformMode::begin() { static_cast<void>(ModesService::addTimer(-static_cast<int64_t>(0b1U << 16U), &onTimer)); }

/**
 * @brief Advances the ring buffer by one column and updates only changed pixels.
 */
void WaveformMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    const float amp{baseAmp + (ampDrift * sinf(ampPhase))};
    const float freq{baseFreq + (freqDrift * sinf(freqPhase))};
    const float yFloat{centerY + (amp * sinf(wavePhase))};
    uint8_t prevY{history[head]};
    history[head] = static_cast<uint8_t>(std::clamp<int>(lroundf(yFloat), 0, static_cast<int>(Display::grid::maxY)));
    if (++head == Display::grid::columns)
    {
        head = 0U;
    }
    uint8_t idx{head};
    for (uint8_t x{0U}; x < Display::grid::columns; ++x)
    {
        const uint8_t nextY{history[idx]};
        if (prevY != nextY)
        {
            if (prevY < Display::grid::rows)
            {
                DisplayService::setPixel(x, prevY, false);
            }
            DisplayService::setPixel(x, nextY, true);
            prevY = nextY;
        }
        if (++idx == Display::grid::columns)
        {
            idx = 0U;
        }
    }
    ampPhase = wrapPhase(ampPhase + 5.3e-2F);
    freqPhase = wrapPhase(freqPhase + 3.7e-2F);
    wavePhase = wrapPhase(wavePhase + freq);
}

bool __time_critical_func(WaveformMode::onTimer)(repeating_timer *rt)
{
    static_cast<WaveformMode *>(rt->user_data)->tick = true;
    return true;
}

float WaveformMode::wrapPhase(float phase) { return phase >= twoPi ? phase - twoPi : phase; }
