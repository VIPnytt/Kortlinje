#include "modes/EpochCounterMode.h"

#include "services/DisplayService.h"

EpochCounterMode::~EpochCounterMode() { cancel_repeating_timer(&timer); }

void EpochCounterMode::begin()
{
    DisplayService::fillFrame(false);
    add_repeating_timer_us(-1'000'000LL, &onTimer, this, &timer);
}

/**
 * @brief Displays the current Unix epoch time in binary on the device grid.
 *
 * The display is refreshed when the epoch value changes, with 32 bits arranged
 * across 2 rows of four 4-bit nibbles using 1-by-4 vertical bars.
 */
void EpochCounterMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    const time_t epoch{time(nullptr)};
    for (uint8_t idx{0U}; idx < 32U; ++idx)
    {
        const uint8_t column{static_cast<uint8_t>(idx % 16U)};
        const uint8_t y{static_cast<uint8_t>(Display::grid::maxY - 3U - ((idx / 16U) * 5U))};
        DisplayService::drawLineVertical(
            static_cast<uint8_t>(Display::grid::maxX - 1U - (column * 2U) - ((column / 4U) * 3U)),
            y,
            static_cast<uint8_t>(y + 3U),
            ((static_cast<std::make_unsigned_t<time_t>>(epoch) >> idx) & std::make_unsigned_t<time_t>{1ULL}) != 0U);
    }
}

bool __time_critical_func(EpochCounterMode::onTimer)(repeating_timer *timer_data)
{
    static_cast<EpochCounterMode *>(timer_data->user_data)->tick = true;
    return true;
}
