#include "extensions/PhotocellExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/Kortlinje.h"
#include "constants/board.h"
#include "extensions/MqttExtension.h"
#include "handlers/ConfigHandler.h"
#include "pio/photocell.pio.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <ArduinoJson.h>
#include <hardware/irq.h>
#include <hardware/pio.h>
#include <string>

namespace Photocell
{
constexpr uint offset{0U};
constexpr uint sm0{0U};
constexpr uint32_t timeoutSeconds{30U};
constexpr uint32_t holdLoops{static_cast<uint32_t>(((static_cast<uint64_t>(SYS_CLK_HZ) * timeoutSeconds) /
                                                    (65'536ULL * static_cast<uint64_t>(photocell_HOLD_CYCLES))) -
                                                   1ULL)};
static_assert(holdLoops != 0U);
constexpr uint32_t pollLoops{
    []() consteval -> uint32_t
    {
        constexpr uint64_t targetTicks{static_cast<uint64_t>(SYS_CLK_HZ) * timeoutSeconds};
        constexpr auto totalTicks{
            [](uint64_t loops) consteval -> uint64_t
            { return loops * (((loops + 1ULL) * static_cast<uint64_t>(photocell_e9_WAIT_CYCLES)) + 3ULL); }};
        uint64_t low{1ULL};
        uint64_t high{1ULL << 16U};
        while (low < high)
        {
            const uint64_t mid{(low + high + 1ULL) / 2ULL};
            if (totalTicks(mid) <= targetTicks)
            {
                low = mid;
            }
            else
            {
                high = mid - 1ULL;
            }
        }
        return static_cast<uint32_t>(
            (targetTicks - totalTicks(low)) <= (totalTicks(low + 1ULL) - targetTicks) ? low : (low + 1ULL));
    }()};
static_assert(pollLoops != 0U);
} // namespace Photocell

void PhotocellExtension::configure()
{
    if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        pio_add_program_at_offset(pio2, &photocell_e9_program, Photocell::offset);
    }
    else
    {
        pio_add_program_at_offset(pio2, &photocell_program, Photocell::offset);
    }
    pio_sm_claim(pio2, Photocell::sm0);
}

void PhotocellExtension::begin()
{
    static_assert(Photocell::sm0 == 0U);
    ConfigHandler::get(name, "detecting", detecting);
    if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        pio_sm_config config{photocell_e9_program_get_default_config(Photocell::offset)};
        sm_config_set_sideset_pin_base(&config, Kortlinje::pin::light_sense);
        sm_config_set_jmp_pin(&config, Kortlinje::pin::light_sense);
        gpio_set_drive_strength(Kortlinje::pin::light_sense, gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
        pio_sm_init(pio2, Photocell::sm0, Photocell::offset + photocell_e9_offset_poll, &config);
        pio_sm_put(pio2, Photocell::sm0, Photocell::pollLoops);
        pio_sm_exec(pio2, Photocell::sm0, pio_encode_pull(false, false));
        pio_sm_exec(pio2, Photocell::sm0, pio_encode_mov_not(pio_src_dest::pio_x, pio_src_dest::pio_null));
        pio_sm_set_pins_with_mask(pio2, Photocell::sm0, 0U, 0b1U << Kortlinje::pin::light_sense);
    }
    else
    {
        pio_sm_config config{photocell_program_get_default_config(Photocell::offset)};
        sm_config_set_clkdiv_int_frac8(&config, 0U, 0U);
        sm_config_set_jmp_pin(&config, Kortlinje::pin::light_sense);
        pio_sm_init(pio2, Photocell::sm0, Photocell::offset, &config);
        pio_sm_put(pio2, Photocell::sm0, Photocell::holdLoops);
        pio_sm_exec(pio2, Photocell::sm0, pio_encode_pull(false, false));
    }
    gpio_set_pulls(Kortlinje::pin::light_sense, false, false);
    pio_sm_set_consecutive_pindirs(pio2, Photocell::sm0, Kortlinje::pin::light_sense, 1U, false);
    pio_gpio_init(pio2, Kortlinje::pin::light_sense);
    irq_set_exclusive_handler(irq_num_rp2350::PIO2_IRQ_0, &onIrq);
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

bool PhotocellExtension::isDetecting() const { return detecting; }

bool PhotocellExtension::isLit() const { return lit; }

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

void __time_critical_func(PhotocellExtension::onIrq)()
{
    while (!pio_sm_is_rx_fifo_empty(pio2, Photocell::sm0))
    {
        lit = pio_sm_get(pio2, Photocell::sm0) != 0U;
        pending = true;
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
    lit = false;
    if (detecting)
    {
        pio_sm_restart(pio2, Photocell::sm0);
        pio_sm_clkdiv_restart(pio2, Photocell::sm0);
        if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
        {
            pio_sm_exec(pio2, Photocell::sm0, pio_encode_mov_not(pio_src_dest::pio_x, pio_src_dest::pio_null));
            pio_sm_exec(pio2, Photocell::sm0, pio_encode_jmp(Photocell::offset + photocell_e9_offset_poll));
        }
        else
        {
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
