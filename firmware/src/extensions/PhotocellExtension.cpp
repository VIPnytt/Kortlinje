#include "extensions/PhotocellExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/Kortlinje.h"
#include "constants/board.h"
#include "extensions/MqttExtension.h"
#include "handlers/ConfigHandler.h"
#include "pio/photocell.pio.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"
#include "services/ExtensionsService.h"

#include <ArduinoJson.h>
#include <hardware/clocks.h>
#include <hardware/irq.h>
#include <hardware/pio.h>
#include <meta>
#include <string>

namespace Photocell
{
constexpr uint offset{PIO_INSTRUCTION_COUNT - photocell_program.length};
constexpr uint offsetE9{PIO_INSTRUCTION_COUNT - photocell_e9_program.length};
constexpr uint sm0{0U};
} // namespace Photocell

void PhotocellExtension::configure()
{
    if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        pio_add_program_at_offset(pio2, &photocell_e9_program, Photocell::offsetE9);
    }
    else
    {
        pio_add_program_at_offset(pio2, &photocell_program, Photocell::offset);
    }
    pio_sm_claim(pio2, Photocell::sm0);
}

void PhotocellExtension::begin()
{
    ConfigHandler::get(name, "detecting", detecting);
    if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        pio_sm_config config{photocell_e9_program_get_default_config(Photocell::offsetE9)};
        sm_config_set_jmp_pin(&config, Kortlinje::pin::light_sense);
        sm_config_set_sideset_pins(&config, Kortlinje::pin::light_sense);
        sm_config_set_clkdiv_int_frac8(&config, clock_get_hz(clock_num_rp2350::clk_sys) / (0b1U << 21U), 0U);
        sm_config_set_in_shift(&config, false, true, 32U);
        pio_gpio_init(pio2, Kortlinje::pin::light_sense);
        gpio_disable_pulls(Kortlinje::pin::light_sense);
        gpio_set_input_enabled(Kortlinje::pin::light_sense, true);
        gpio_set_drive_strength(Kortlinje::pin::light_sense, gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
        pio_sm_set_pins_with_mask(pio2, Photocell::sm0, 0U, 1U << Kortlinje::pin::light_sense);
        pio_sm_set_consecutive_pindirs(pio2, Photocell::sm0, Kortlinje::pin::light_sense, 1U, false);
        pio_sm_init(pio2, Photocell::sm0, Photocell::offsetE9 + photocell_e9_wrap_target, &config);
        pio_sm_exec(pio2, Photocell::sm0, pio_encode_mov(pio_src_dest::pio_osr, pio_src_dest::pio_null));
    }
    else
    {
        pio_sm_config config{photocell_program_get_default_config(Photocell::offset)};
        sm_config_set_in_pins(&config, Kortlinje::pin::light_sense);
        sm_config_set_clkdiv_int_frac8(&config, 0U, 0U);
        sm_config_set_in_shift(&config, false, true, 32U);
        pio_gpio_init(pio2, Kortlinje::pin::light_sense);
        gpio_disable_pulls(Kortlinje::pin::light_sense);
        gpio_set_input_enabled(Kortlinje::pin::light_sense, true);
        pio_sm_init(pio2, Photocell::sm0, Photocell::offset, &config);
        pio_sm_exec(pio2, Photocell::sm0, pio_encode_set(pio_src_dest::pio_x, 1U));
    }
    pio_sm_clear_fifos(pio2, Photocell::sm0);
    irq_set_exclusive_handler(irq_num_rp2350::PIO2_IRQ_0, &onPio);
    pio_set_irq0_source_enabled(pio2, pio_interrupt_source::pis_sm0_rx_fifo_not_empty, true);
    irq_set_enabled(irq_num_rp2350::PIO2_IRQ_0, true);
    if (detecting)
    {
        pio_sm_set_enabled(pio2, Photocell::sm0, true);
    }
}

void PhotocellExtension::handle()
{
    if (pending)
    {
        pending = false;
        if (detecting)
        {
            DisplayService::setPower(lit);
        }
        transmit();
    }
}

void PhotocellExtension::cancelAlarm()
{
    const alarm_id_t _alarmId{alarmId};
    if (_alarmId > 0)
    {
        alarmId = 0;
        cancel_alarm(_alarmId);
    }
}

bool PhotocellExtension::isDetecting() const { return detecting; }

bool PhotocellExtension::isLit() const { return lit; }

int64_t __time_critical_func(PhotocellExtension::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    static_cast<void>(user_data);
    alarmId = 0;
    lit = false;
    pending = true;
    return 0LL;
}

/**
 * @brief Adds Home Assistant discovery entries for photocell activation and illuminance.
 *
 * @param discovery JSON document receiving the discovery configuration.
 * @param unique Prefix used to generate unique entity identifiers.
 */
void PhotocellExtension::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_detect")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::command_template].set(R"({"detect":{{value}}})");
        component[HomeAssistant::Abbreviations::command_topic].set(
            std::define_static_string(std::string{stateTopic} + "/set"));
        component[HomeAssistant::Abbreviations::icon].set("mdi:brightness-auto");
        component[HomeAssistant::Abbreviations::name].set(name);
        component[HomeAssistant::Abbreviations::payload_off].set("false");
        component[HomeAssistant::Abbreviations::payload_on].set("true");
        component[HomeAssistant::Abbreviations::platform].set("switch");
        component[HomeAssistant::Abbreviations::state_off].set("False");
        component[HomeAssistant::Abbreviations::state_on].set("True");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.detect}}");
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_lit")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::device_class].set("light");
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::icon].set("mdi:theme-light-dark");
        component[HomeAssistant::Abbreviations::name].set(name);
        component[HomeAssistant::Abbreviations::payload_off].set("False");
        component[HomeAssistant::Abbreviations::payload_on].set("True");
        component[HomeAssistant::Abbreviations::platform].set("binary_sensor");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.lit}}");
    }
}

void __time_critical_func(PhotocellExtension::onPio)()
{
    while (!pio_sm_is_rx_fifo_empty(pio2, Photocell::sm0))
    {
        if (pio_sm_get(pio2, Photocell::sm0) != 0U)
        {
            cancelAlarm();
            if (!lit)
            {
                lit = true;
                pending = true;
            }
        }
        else if (lit && alarmId <= 0L)
        {
            alarmId = add_alarm_in_us(0b1ULL << 25U, &onAlarm, nullptr, true);
        }
    }
}

void PhotocellExtension::onReceive(JsonObjectConst payload, std::string_view source)
{
    if (payload["detect"].is<bool>())
    {
        setDetection(payload["detect"].as<bool>());
    }
}

void PhotocellExtension::setDetection(bool detect)
{
    if (detect == detecting)
    {
        return;
    }
    detecting = detect;
    pio_sm_set_enabled(pio2, Photocell::sm0, false);
    pio_sm_clear_fifos(pio2, Photocell::sm0);
    cancelAlarm();
    lit = false;
    if (detecting)
    {
        pio_sm_restart(pio2, Photocell::sm0);
        if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
        {
            pio_sm_exec(pio2, Photocell::sm0, pio_encode_mov(pio_src_dest::pio_osr, pio_src_dest::pio_null));
            pio_sm_exec(pio2, Photocell::sm0, pio_encode_jmp(Photocell::offsetE9 + photocell_e9_wrap_target));
        }
        else
        {
            pio_sm_exec(pio2, Photocell::sm0, pio_encode_set(pio_src_dest::pio_x, 1U));
            pio_sm_exec(pio2, Photocell::sm0, pio_encode_jmp(Photocell::offset));
        }
        pio_sm_set_enabled(pio2, Photocell::sm0, true);
    }
    else if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        pio_sm_set_consecutive_pindirs(pio2, Photocell::sm0, Kortlinje::pin::light_sense, 1U, false);
    }
    ConfigHandler::set(name, "detecting", detecting);
    pending = true;
}

void PhotocellExtension::transmit()
{
    JsonDocument doc{};
    doc["detect"].set(detecting);
    doc["lit"].set(lit);
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
