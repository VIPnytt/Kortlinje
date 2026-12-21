#include "modes/DateMode.h"

#include "fonts/KortlinjeFont.h"
#include "handlers/TextHandler.h"
#include "services/DisplayService.h"
#include "services/ModesService.h"

#include <string>

void DateMode::begin() { static_cast<void>(ModesService::addTimer(-static_cast<int64_t>(0b1U << 20U), &onTimer)); }

void DateMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    now = time(nullptr);
    if (localtime_r(&now, &local) != nullptr && day != local.tm_mday)
    {
        day = local.tm_mday;
        month = local.tm_mon;
        DisplayService::fillFrame(false);
        const KortlinjeFont font{};
        TextHandler(months[static_cast<size_t>(month)], font).draw((Display::grid::columns / 2U) - 21U);
        const TextHandler _day{TextHandler(std::to_string(day), font)};
        _day.draw((Display::grid::columns / 2U) + 21U - _day.getWidth());
    }
}

bool __time_critical_func(DateMode::onTimer)(repeating_timer *rt)
{
    static_cast<DateMode *>(rt->user_data)->tick = true;
    return true;
}
