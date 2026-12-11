#include "modes/LeafFallMode.h"

#include "services/ModesService.h"

#include <pico/rand.h>

/**
 * @brief Initializes leaf coordinates and renders the initial frame.
 */
void LeafFallMode::begin()
{
    DisplayService::fillFrame(false);
    for (Leaf &leaf : leaves)
    {
        do
        {
            leaf.x = static_cast<uint8_t>(get_rand_32() % Display::grid::columns);
            leaf.y = static_cast<uint8_t>(get_rand_32() % Display::grid::rows);
        } while (DisplayService::getPixel(leaf.x, leaf.y));
        DisplayService::setPixel(leaf.x, leaf.y, true);
    }
    static_cast<void>(ModesService::addTimer(-static_cast<int64_t>(0b1U << 16U), &onTimer));
}

/**
 * @brief Probabilistically advances leaves on each timer tick.
 */
void LeafFallMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    for (Leaf &leaf : leaves)
    {
        if ((get_rand_32() % (0b1U << 3U)) == 0U)
        {
            if (leaf.y >= Display::grid::maxY)
            {
                DisplayService::setPixel(leaf.x, leaf.y, false);
                leaf.y = 0U;
                do
                {
                    leaf.x = static_cast<uint8_t>(get_rand_32() % Display::grid::columns);
                } while (DisplayService::getPixel(leaf.x, leaf.y));
                DisplayService::setPixel(leaf.x, leaf.y, true);
            }
            else
            {
                uint8_t nextX{leaf.x};
                uint8_t nextY{leaf.y};
                const uint32_t dir{get_rand_32() % (0b1U << 2U)};
                if (dir == 0U && leaf.x != 0U)
                {
                    --nextX;
                }
                else if (dir == 1U && leaf.x < Display::grid::maxX)
                {
                    ++nextX;
                }
                else
                {
                    ++nextY;
                }
                if (!DisplayService::getPixel(nextX, nextY))
                {
                    DisplayService::setPixel(leaf.x, leaf.y, false);
                    leaf.x = nextX;
                    leaf.y = nextY;
                    DisplayService::setPixel(leaf.x, leaf.y, true);
                }
            }
        }
    }
}

bool __time_critical_func(LeafFallMode::onTimer)(repeating_timer *rt)
{
    static_cast<LeafFallMode *>(rt->user_data)->tick = true;
    return true;
}
