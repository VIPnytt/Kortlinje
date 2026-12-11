#include "modes/FireworkMode.h"

#include "services/ModesService.h"

#include <pico/rand.h>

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
        if (rocketY <= static_cast<uint8_t>(get_rand_32() % ((Display::grid::rows / 2U) + 1U)))
        {
            radius = 0U;
            maxRadius = static_cast<uint8_t>(1U + (get_rand_32() % (Display::grid::rows / 2U)));
        }
        alarmId = ModesService::addAlarm(get_rand_32() % (0b1U << 16U), &onAlarm);
    }
    else if (radius < maxRadius)
    {
        ++radius;
        DisplayService::drawCircleSolid(rocketX, rocketY, radius, true);
        alarmId = ModesService::addAlarm(
            radius < maxRadius ? 0b1ULL << 17U : (0b1ULL << 18U) + (get_rand_32() % ((0b1U << 20U) - (0b1U << 18U))),
            &onAlarm);
    }
    else
    {
        DisplayService::drawCircleSolid(rocketX, rocketY, radius, false);
        maxRadius = 0U;
        rocketX = static_cast<uint8_t>(get_rand_32() % Display::grid::columns);
        rocketY = Display::grid::rows;
        alarmId = ModesService::addAlarm(get_rand_32() % (0b1U << 20U), &onAlarm);
    }
}

int64_t __time_critical_func(FireworkMode::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    auto *self{static_cast<FireworkMode *>(user_data)};
    self->alarmId = 0;
    self->tick = true;
    return 0LL;
}
