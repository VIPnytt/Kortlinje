#include "modes/FireworkMode.h"

#include <api\Common.h>

FireworkMode::~FireworkMode() { stopAlarm(); }

void FireworkMode::begin()
{
    stage = 0U;
    rocketY = Display::grid::rows;
    radius = 0U;
}

void FireworkMode::handle()
{
    switch (stage)
    {
    case 1U:
        launching();
        break;
    case 2U:
        exploding();
        break;
    default:
        pad();
        break;
    }
}

/**
 * @brief Initializes a rocket launch when the firework trigger is activated.
 *
 * Selects a random launch column, places the rocket below the display, and
 * sets the mode to the launching stage.
 */
void FireworkMode::pad()
{
    if (tick)
    {
        tick = false;
        rocketX = static_cast<uint8_t>(random(static_cast<long>(Display::grid::columns)));
        rocketY = Display::grid::rows;
        stage = 1U;
    }
    startAlarm(static_cast<uint64_t>(random(static_cast<long>(0b1U << 18U))));
}

/**
 * @brief Moves the rocket upward and begins the explosion stage at a random height in the upper half of the display.
 */
void FireworkMode::launching()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    if (rocketY < Display::grid::rows)
    {
        DisplayService::setPixel(rocketX, rocketY, false);
    }
    --rocketY;
    DisplayService::setPixel(rocketX, rocketY, true);
    if (rocketY <= random(static_cast<long>((Display::grid::rows / 2U) + 1U)))
    {
        radius = 0U;
        maxRadius = static_cast<uint8_t>(random(1L, static_cast<long>(Display::grid::rows / 2U) + 1U));
        stage = 2U;
    }
    startAlarm(0b1U << 17U);
}

/**
 * @brief Advances the firework explosion, renders its expanding ellipse, and clears it once maximum radius is reached.
 */
void FireworkMode::exploding()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    if (radius < maxRadius)
    {
        ++radius;
        DisplayService::drawCircleSolid(rocketX, rocketY, radius, true);
        startAlarm(radius < maxRadius
                       ? 0b1U << 18U
                       : static_cast<uint32_t>(random(static_cast<long>(0b1U << 18U), static_cast<long>(0b1U << 21U))));
    }
    else
    {
        DisplayService::drawCircleSolid(rocketX, rocketY, radius, false);
        stage = 0U;
    }
}

int64_t __time_critical_func(FireworkMode::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    auto *self{static_cast<FireworkMode *>(user_data)};
    self->alarmId = 0L;
    self->tick = true;
    return 0LL;
}

void FireworkMode::startAlarm(uint64_t delayUs)
{
    stopAlarm();
    alarmId = add_alarm_in_us(delayUs, &onAlarm, this, true);
}

void FireworkMode::stopAlarm()
{
    const alarm_id_t _alarmId{alarmId};
    if (_alarmId > 0L)
    {
        alarmId = 0L;
        cancel_alarm(_alarmId);
    }
    tick = false;
}
