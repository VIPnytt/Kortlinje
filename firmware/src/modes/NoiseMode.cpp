#include "modes/NoiseMode.h"

#include "services/ModesService.h"

#include <api/Common.h>

void NoiseMode::begin()
{
    it = dots.begin();
    static_cast<void>(ModesService::addTimer(-static_cast<int64_t>(0b1U << 12U), &onTimer));
}

/**
 * @brief Randomly relocates a subset of noise dots on each timer tick.
 */
void NoiseMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    DisplayService::setPixel(*it, false);
    *it = static_cast<size_t>(random(static_cast<long>(Display::grid::pixels)));
    DisplayService::setPixel(*it, true);
    if (++it == dots.end())
    {
        it = dots.begin();
    }
}

bool __time_critical_func(NoiseMode::onTimer)(repeating_timer *rt)
{
    static_cast<NoiseMode *>(rt->user_data)->tick = true;
    return true;
}
