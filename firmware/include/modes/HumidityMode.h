#pragma once

#include "modules/ModeModule.h"

#include <string>

class HumidityMode final : public ModeModule
{
private:
    static inline volatile bool pending{false};
    bool tick{true};

    static inline volatile uint8_t humidity{0U};

    void transmit();

public:
    static constexpr std::string_view name{"Humidity"};

    explicit HumidityMode() : ModeModule(name) {};

    void handle() override;
    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
    void onReceive(JsonObjectConst payload, std::string_view source) override;

    static void set(uint8_t _humidity);
    static void set(float _humidity);
};
