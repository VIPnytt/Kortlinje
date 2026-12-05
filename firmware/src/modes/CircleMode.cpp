#include "modes/CircleMode.h"

#include "services/ModesService.h"

void CircleMode::begin() { static_cast<void>(ModesService::addTimer(-static_cast<int64_t>(0b1U << 16U), &onTimer)); }

/**
 * @brief Advances the expanding concentric-circle animation on each timer tick.
 */
void CircleMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    bool _lit{lit};
    for (uint8_t _radius{radius}; _radius <= maxRadius; _radius += 3U)
    {
        DisplayService::drawCircleOutline(x, y, static_cast<float>(_radius), _lit);
        _lit = !_lit;
    }
    ++radius;
    if (radius > 3U)
    {
        radius = 1U;
        lit = !lit;
    }
}

bool __time_critical_func(CircleMode::onTimer)(repeating_timer *rt)
{
    static_cast<CircleMode *>(rt->user_data)->tick = true;
    return true;
}
