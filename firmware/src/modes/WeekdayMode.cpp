#include "modes/WeekdayMode.h"

#include "fonts/KortlinjeFont.h"
#include "handlers/TextHandler.h"
#include "services/DisplayService.h"
#include "services/ModesService.h"

#include <string>

void WeekdayMode::begin() { static_cast<void>(ModesService::addTimer(-static_cast<int64_t>(0b1U << 20U), &onTimer)); }

void WeekdayMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    now = time(nullptr);
    if (localtime_r(&now, &local) != nullptr && weekday != local.tm_wday)
    {
        weekday = local.tm_wday;
        DisplayService::fillFrame(false);
        const KortlinjeFont font{};
        TextHandler(weekdays[static_cast<size_t>(weekday)], font).draw();
    }
}

bool __time_critical_func(WeekdayMode::onTimer)(repeating_timer *rt)
{
    static_cast<WeekdayMode *>(rt->user_data)->tick = true;
    return true;
}
