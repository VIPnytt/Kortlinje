#include "modes/StarsMode.h"

#include <api/Common.h>

StarsMode::~StarsMode() { cancel_repeating_timer(&timer); }

void StarsMode::begin()
{
    DisplayService::fillFrame(false);
    add_repeating_timer_us(-static_cast<int64_t>(0b1U << 17U), &onTimer, this, &timer);
}

/**
 * @brief Advances the star animation by toggling stars on and off with randomized delays.
 */
void StarsMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    for (Star &star : stars)
    {
        if (star.delay != 0U)
        {
            --star.delay;
        }
        else if (star.lit)
        {
            DisplayService::setPixel(star.idx, false);
            star.lit = false;
            star.delay = static_cast<uint8_t>(random(static_cast<long>(0b1U << 8U)));
        }
        else
        {
            do
            {
                star.idx = static_cast<size_t>(random(static_cast<long>(Display::grid::pixels)));
            } while (DisplayService::getPixel(star.idx));
            DisplayService::setPixel(star.idx, true);
            star.lit = true;
            star.delay = static_cast<uint8_t>(random(static_cast<long>(0b1U << 8U)));
        }
    }
}

bool __time_critical_func(StarsMode::onTimer)(repeating_timer *rt)
{
    static_cast<StarsMode *>(rt->user_data)->tick = true;
    return true;
}
