#include "extensions/ClimateExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/Kortlinje.h"
#include "extensions/MqttExtension.h"
#include "modes/HumidityMode.h"
#include "modes/TemperatureMode.h"
#include "pio/climate.pio.h"
#include "services/ConnectivityService.h"
#include "services/DeviceService.h"

#include <bit>
#include <hardware/clocks.h>
#include <hardware/irq.h>
#include <hardware/pio.h>
#include <meta>
#include <string>

namespace Climate
{
constexpr uint offset{0U};
constexpr uint sm0{0U};
} // namespace Climate

void ClimateExtension::configure()
{
    pio_add_program_at_offset(pio1, &climate_program, Climate::offset);
    pio_sm_claim(pio1, Climate::sm0);
}

void ClimateExtension::begin()
{
    pio_sm_config config{climate_program_get_default_config(Climate::offset)};
    sm_config_set_sideset_pins(&config, Kortlinje::pin::climate_en);
    sm_config_set_in_pins(&config, Kortlinje::pin::climate_pdm);
    sm_config_set_jmp_pin(&config, Kortlinje::pin::climate_pdm);
    sm_config_set_in_shift(&config, false, false, 32U);
    sm_config_set_clkdiv_int_frac8(&config, clock_get_hz(clock_num_rp2350::clk_sys) / 29'510U, 0U);
    pio_gpio_init(pio1, Kortlinje::pin::climate_en);
    pio_gpio_init(pio1, Kortlinje::pin::climate_pdm);
    gpio_pull_down(Kortlinje::pin::climate_pdm);
    gpio_set_drive_strength(Kortlinje::pin::climate_en, gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
    pio_sm_set_consecutive_pindirs(pio1, Climate::sm0, Kortlinje::pin::climate_en, 1U, true);
    pio_sm_set_consecutive_pindirs(pio1, Climate::sm0, Kortlinje::pin::climate_pdm, 1U, false);
    pio_sm_init(pio1, Climate::sm0, Climate::offset + climate_offset_start, &config);
    irq_set_exclusive_handler(irq_num_rp2350::PIO1_IRQ_0, &onIrq);
    pio_set_irq0_source_enabled(pio1, pio_interrupt_source::pis_sm0_rx_fifo_not_empty, true);
    irq_set_enabled(irq_num_rp2350::PIO1_IRQ_0, true);
    pio_sm_set_enabled(pio1, Climate::sm0, true);
}

void ClimateExtension::handle()
{
    if (tick)
    {
        tick = false;
        const uint32_t _payload{payload};
        humidity = static_cast<uint8_t>(_payload >> 16U);
        if constexpr (Kortlinje::device::temperature_unit == "°C")
        {
            temperature = static_cast<float>(static_cast<int16_t>(_payload)) * .1F;
        }
        else if constexpr (Kortlinje::device::temperature_unit == "°F")
        {
            temperature = (static_cast<float>(static_cast<int16_t>(_payload)) * .18F) + 32.F;
        }
        else
        {
            temperature = (static_cast<float>(static_cast<int16_t>(_payload)) * .1F) + 273.15F;
        }
        HumidityMode::set(humidity);
        TemperatureMode::set(temperature);
        ConnectivityService::advertise(humidity, static_cast<int16_t>(_payload));
        transmit();
    }
}

void ClimateExtension::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_humidity")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::device_class].set("humidity");
        component[HomeAssistant::Abbreviations::name].set("Humidity");
        component[HomeAssistant::Abbreviations::platform].set("sensor");
        component[HomeAssistant::Abbreviations::state_class].set("measurement");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::unit_of_measurement].set("%");
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.humidity}}");
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_temperature")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::device_class].set("temperature");
        component[HomeAssistant::Abbreviations::name].set("Temperature");
        component[HomeAssistant::Abbreviations::platform].set("sensor");
        component[HomeAssistant::Abbreviations::state_class].set("measurement");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        if constexpr (Kortlinje::device::temperature_unit != "°F")
        {
            component[HomeAssistant::Abbreviations::suggested_display_precision].set(1U);
        }
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::unit_of_measurement].set(Kortlinje::device::temperature_unit);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.temperature}}");
    }
}

void __time_critical_func(ClimateExtension::onIrq)()
{
    while (!pio_sm_is_rx_fifo_empty(pio1, Climate::sm0))
    {
        const uint32_t _payload{std::byteswap(~pio_sm_get(pio1, Climate::sm0))};
        if (_payload != payload && static_cast<uint8_t>(0xA5U + _payload + (_payload >> 8U) + (_payload >> 16U)) ==
                                       static_cast<uint8_t>(_payload >> 24U))
        {
            payload = _payload;
            tick = true;
        }
    }
}

void ClimateExtension::transmit()
{
    JsonDocument doc{};
    doc["humidity"].set(humidity);
    doc["temperature"].set(temperature);
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
