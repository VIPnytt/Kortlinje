#include "modes/BlinkMode.h"

#include "services/DisplayService.h"
#include "services/ModesService.h"

void BlinkMode::begin() { static_cast<void>(ModesService::addTimer(-static_cast<int64_t>(0b1U << 20U), &onTimer)); }

/**
 * @brief Toggles the display state between all pixels lit and unlit on each timer tick.
 */
void BlinkMode::handle()
{
    if (tick)
    {
        tick = false;
        lit = !lit;
        DisplayService::fillFrame(lit);
    }
}

bool __time_critical_func(BlinkMode::onTimer)(repeating_timer *rt)
{
    auto *self{static_cast<BlinkMode *>(rt->user_data)};
    self->tick = true;
    return true;
}
