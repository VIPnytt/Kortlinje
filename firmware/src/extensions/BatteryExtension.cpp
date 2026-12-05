#include "extensions/BatteryExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/board.h"
#include "constants/secrets.h"
#include "extensions/AlarmExtension.h"
#include "extensions/ButtonExtension.h"
#include "extensions/MqttExtension.h"
#include "pio/battery.pio.h"
#include "services/ConnectivityService.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <ArduinoJson.h>
#include <LowPower.h>
#include <WiFi.h>
#include <WiFiNTP.h>
#include <hardware/gpio.h>
#include <hardware/irq.h>
#include <hardware/pio.h>
#include <hardware/powman.h>
#include <hardware/watchdog.h>
#include <meta>
#include <pico/aon_timer.h>
#include <string>
#include <sys/time.h>

namespace Battery
{
constexpr uint irq0{0U};
constexpr uint offset{PIO_INSTRUCTION_COUNT - battery_e9_program.length};
constexpr uint sm1{1U};
} // namespace Battery

void BatteryExtension::configure()
{
    if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        pio_add_program_at_offset(pio1, &battery_e9_program, Battery::offset);
        pio_sm_claim(pio1, Battery::sm1);
    }
}

void BatteryExtension::begin()
{
    if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        pio_sm_config config{battery_e9_program_get_default_config(Battery::offset)};
        sm_config_set_sideset_pins(&config, Kortlinje::pin::power_sense);
        sm_config_set_in_pins(&config, Kortlinje::pin::power_sense);
        sm_config_set_jmp_pin(&config, Kortlinje::pin::power_sense);
        sm_config_set_clkdiv_int_frac8(&config, static_cast<uint32_t>(F_CPU) / (0b1U << 17U), 0U);
        pio_gpio_init(pio1, Kortlinje::pin::power_sense);
        gpio_disable_pulls(Kortlinje::pin::power_sense);
        gpio_set_drive_strength(Kortlinje::pin::power_sense, gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
        pio_sm_set_pins_with_mask(pio1, Battery::sm1, 0U, 0b1U << Kortlinje::pin::power_sense);
        pio_sm_set_consecutive_pindirs(pio1, Battery::sm1, Kortlinje::pin::power_sense, 1U, false);
        pio_sm_init(pio1, Battery::sm1, Battery::offset + battery_e9_offset_vbus, &config);
        pio_interrupt_clear(pio1, Battery::irq0);
        pio_set_irq1_source_enabled(pio1, pio_interrupt_source::pis_interrupt0, true);
        irq_set_exclusive_handler(irq_num_rp2350::PIO1_IRQ_1, &onIrq);
        irq_set_enabled(irq_num_rp2350::PIO1_IRQ_1, true);
        pio_sm_set_enabled(pio1, Battery::sm1, true);
    }
    else
    {
        pinMode(static_cast<pin_size_t>(Kortlinje::pin::power_sense), PinMode::INPUT);
        attachInterrupt(static_cast<pin_size_t>(Kortlinje::pin::power_sense), &onInterrupt, PinStatus::FALLING);
    }
}

void BatteryExtension::handle()
{
    if (pending)
    {
        sleep();
    }
}

void BatteryExtension::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view id{std::define_static_string(std::string{name} + "_voltage")};
    JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
    component[HomeAssistant::Abbreviations::device_class].set("voltage");
    component[HomeAssistant::Abbreviations::entity_category].set("diagnostic");
    component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
    component[HomeAssistant::Abbreviations::icon].set("mdi:battery");
    component[HomeAssistant::Abbreviations::name].set("Battery voltage");
    component[HomeAssistant::Abbreviations::platform].set("sensor");
    component[HomeAssistant::Abbreviations::state_class].set("measurement");
    component[HomeAssistant::Abbreviations::state_topic].set(
        std::define_static_string(std::string{MqttExtension::topicPrefix} + name));
    component[HomeAssistant::Abbreviations::suggested_display_precision].set(2U);
    component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
    component[HomeAssistant::Abbreviations::unit_of_measurement].set("V");
    component[HomeAssistant::Abbreviations::value_template].set("{{value_json.voltage}}");
}

void __time_critical_func(BatteryExtension::onIrq)()
{
    if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        pio_interrupt_clear(pio1, Battery::irq0);
        pending = true;
    }
}

void BatteryExtension::onInterrupt()
{
    if constexpr (Kortlinje::board::type != "RP2350" || Kortlinje::board::revision > 0xA2U)
    {
        pending = true;
    }
}

void BatteryExtension::sleep()
{
    DisplayService::setPower(false);
    static_cast<void>(ButtonExtension::tryAcquireAdc(true));
    voltage = DeviceService::readVsys();
    WiFi.powerOff();
    if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        irq_set_enabled(irq_num_rp2350::PIO1_IRQ_1, false);
        pio_sm_set_enabled(pio1, Battery::sm1, false);
        gpio_init(Kortlinje::pin::power_sense);
        gpio_disable_pulls(Kortlinje::pin::power_sense);
    }
    else
    {
        detachInterrupt(static_cast<pin_size_t>(Kortlinje::pin::power_sense));
    }
    powman_timer_set_1khz_tick_source_lposc();
    aon_timer_start_with_timeofday();
    pending = false;
    watchdog_disable();
    LowPower.dormantUntilPin(static_cast<pin_size_t>(Kortlinje::pin::power_sense), PinStatus::RISING);
    watchdog_enable(16'777U, true);
    timespec wakeTime{};
    if (aon_timer_get_time(&wakeTime))
    {
        timeval restoredTime{};
        restoredTime.tv_sec = wakeTime.tv_sec;
        restoredTime.tv_usec = wakeTime.tv_nsec / 1'000L;
        settimeofday(&restoredTime, nullptr);
    }
    aon_timer_stop();
    if constexpr (Kortlinje::board::type == "RP2350" && Kortlinje::board::revision <= 0xA2U)
    {
        pio_interrupt_clear(pio1, Battery::irq0);
        pio_sm_restart(pio1, Battery::sm1);
        pio_sm_clkdiv_restart(pio1, Battery::sm1);
        pio_sm_exec(pio1, Battery::sm1, pio_encode_jmp(Battery::offset));
        pio_gpio_init(pio1, Kortlinje::pin::power_sense);
        irq_set_enabled(irq_num_rp2350::PIO1_IRQ_1, true);
        pio_sm_set_enabled(pio1, Battery::sm1, true);
    }
    else
    {
        attachInterrupt(static_cast<pin_size_t>(Kortlinje::pin::power_sense), &onInterrupt, PinStatus::FALLING);
    }
    WiFi.powerOn(false);
    ConnectivityService::onTimeOfDay();
    ButtonExtension::releaseAdc();
    DisplayService::setPower(true);
    transmit();
}

void BatteryExtension::transmit() const
{
    JsonDocument doc{};
    doc["voltage"].set(voltage);
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
