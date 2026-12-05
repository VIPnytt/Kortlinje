#pragma once

#include "modules/ModeModule.h"
#include "services/DisplayService.h"

#include <cstdint>
#include <pico/time.h>
#include <string_view>

class FireworkMode final : public ModeModule
{
private:
    volatile bool tick{true};

    uint8_t maxRadius{0U};
    uint8_t radius{0U};
    uint8_t rocketX{Display::grid::columns / 2U};
    uint8_t rocketY{Display::grid::rows};

    alarm_id_t alarmId{0};

    void addAlarm(uint64_t delayUs);

    [[nodiscard]] static int64_t onAlarm(alarm_id_t id, void *user_data);

public:
    static constexpr std::string_view name{"Firework"};

    explicit FireworkMode() : ModeModule(name) {};
    ~FireworkMode() override;

    void handle() override;
};
