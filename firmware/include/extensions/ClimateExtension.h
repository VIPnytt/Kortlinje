#pragma once

#include "modules/ExtensionModule.h"

#include <string_view>

class ClimateExtension final : public ExtensionModule
{
private:
    static inline volatile bool tick{false};

    uint8_t humidity{0U};

    static inline volatile uint32_t payload{0U};

    float temperature{.0F};

    void transmit();

    static void onIrq();

public:
    static constexpr std::string_view name{"Climate"};

    explicit ClimateExtension() : ExtensionModule(name) {};

    void configure() override;
    void begin() override;
    void handle() override;
    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;

    [[nodiscard]] uint8_t getHumidity() const;

    [[nodiscard]] float getTemperature() const;
};
