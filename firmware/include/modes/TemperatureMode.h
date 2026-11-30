#pragma once

#include "modules/ModeModule.h"

#include <string>
#include <string_view>

class TemperatureMode final : public ModeModule
{
private:
    static inline volatile bool pending{false};
    bool tick{true};

    static inline volatile int16_t temperature{0};

    void transmit();

public:
    static constexpr std::string_view name{"Temperature"};

    explicit TemperatureMode() : ModeModule(name) {};

    void handle() override;
    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
    void onReceive(JsonObjectConst payload, std::string_view source) override;

    static void set(int16_t _temperature);
    static void set(float _temperature);
};
