#include "modes/FireworkMode.h"

#include "services/ModesService.h"

#include <api/Common.h>

FireworkMode::~FireworkMode() { ModesService::cancelAlarm(alarmId); }

/**
 * @brief Advances the firework animation by launching the rocket, expanding the burst, and resetting for the next shot.
 */
void FireworkMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    if (maxRadius == 0U)
    {
        if (rocketY < Display::grid::rows)
        {
            DisplayService::setPixel(rocketX, rocketY, false);
        }
        --rocketY;
        DisplayService::setPixel(rocketX, rocketY, true);
        if (rocketY <= static_cast<uint8_t>(random(static_cast<long>((Display::grid::rows / 2U) + 1U))))
        {
            radius = 0U;
            maxRadius = static_cast<uint8_t>(random(1L, static_cast<long>(Display::grid::rows / 2U) + 1U));
        }
        addAlarm(0b1ULL << 16U);
    }
    else if (radius < maxRadius)
    {
        ++radius;
        DisplayService::drawCircleSolid(rocketX, rocketY, radius, true);
        addAlarm(radius < maxRadius
                     ? 0b1ULL << 17U
                     : static_cast<uint64_t>(random(static_cast<long>(0b1U << 18U), static_cast<long>(0b1U << 20U))));
    }
    else
    {
        DisplayService::drawCircleSolid(rocketX, rocketY, radius, false);
        maxRadius = 0U;
        rocketX = static_cast<uint8_t>(random(static_cast<long>(Display::grid::columns)));
        rocketY = Display::grid::rows;
        addAlarm(static_cast<uint64_t>(random(static_cast<long>(0b1U << 20U))));
    }
}

void FireworkMode::addAlarm(uint64_t delayUs) { alarmId = ModesService::addAlarm(delayUs, &onAlarm); }

int64_t __time_critical_func(FireworkMode::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    auto *self{static_cast<FireworkMode *>(user_data)};
    self->alarmId = 0;
    self->tick = true;
    return 0LL;
}
