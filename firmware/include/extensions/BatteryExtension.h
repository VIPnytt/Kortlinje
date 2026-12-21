#pragma once

#include "modules/ExtensionModule.h"

#include <ArduinoJson.h>
#include <string_view>

class BatteryExtension final : public ExtensionModule
{
private:
    static inline volatile bool pending{false};

    float voltage{0.F};

    void sleep();
    void transmit() const;

    static void onInterrupt();
    static void onIrq();

public:
    static constexpr std::string_view name{"Battery"};

    explicit BatteryExtension() : ExtensionModule(name) {};

    void configure() override;
    void begin() override;
    void handle() override;

    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
};
