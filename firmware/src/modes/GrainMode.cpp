#include "modes/GrainMode.h"

#include "services/DisplayService.h"

#include <api/Common.h>

GrainMode::~GrainMode() { cancel_repeating_timer(&timer); }

void GrainMode::begin() { add_repeating_timer_us(-static_cast<int64_t>(0b1U << 8U), &onTimer, this, &timer); }

void GrainMode::handle()
{
    if (tick)
    {
        tick = false;
        const size_t idx{static_cast<size_t>(random(static_cast<long>(Display::grid::pixels)))};
        DisplayService::setPixel(idx, !DisplayService::getPixel(idx));
    }
}

bool __time_critical_func(GrainMode::onTimer)(repeating_timer *rt)
{
    static_cast<GrainMode *>(rt->user_data)->tick = true;
    return true;
}
