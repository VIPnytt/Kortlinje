#include "services/DeviceService.h"

#include "constants/HomeAssistant.h"
#include "constants/Kortlinje.h"
#include "extensions/ButtonExtension.h"
#include "extensions/MqttExtension.h"
#include "handlers/ConfigHandler.h"
#include "handlers/HttpHandler.h"
#include "services/ConnectivityService.h"
#include "services/ModesService.h"

#include <cstdio>
#include <hardware/adc.h>
#include <hardware/structs/powman.h>
#include <hardware/sync.h>
#include <hardware/watchdog.h>
#include <list>
#include <memory>
#include <meta>
#include <pico/cyw43_arch.h>
#include <pico/platform.h>
#include <string>

void DeviceService::begin0()
{
    abnormalReset =
        watchdog_enable_caused_reboot() ||
        ((powman_hw->chip_reset & (POWMAN_CHIP_RESET_HAD_BOR_BITS | POWMAN_CHIP_RESET_HAD_GLITCH_DETECT_BITS)) != 0U);
    watchdog_enable(16'777U, true);
    constexpr auto banner{std::define_static_array(std::string{"Kortlinje v"} + Kortlinje::version + "\n")};
    std::fwrite(banner.data(), 1U, banner.size(), stdout);
    ConfigHandler::begin();
    extensions.configure();
    connectivity.begin();
    webServer.begin();
    extensions.begin();
    ready.store(true, std::memory_order_release);
    __sev();
    release();
}

void DeviceService::begin1()
{
    modes.configure();
    display.begin();
    fonts.begin();
    while (!ready.load(std::memory_order_acquire))
    {
        __wfe();
    }
    modes.begin();
}

void DeviceService::handle0()
{
    if (alive.exchange(false, std::memory_order_relaxed))
    {
        watchdog_update();
    }
    connectivity.handle();
    webServer.handle();
    extensions.handle();
    display.handle0();
    modes.handle0();
    if (transmitPending.load(std::memory_order_acquire))
    {
        std::list<PendingTransmit> node{};
        const uint32_t irq{save_and_disable_interrupts()};
        while (transmitLock.test_and_set(std::memory_order_acquire))
        {
            tight_loop_contents();
        }
        if (!transmitQueue.empty())
        {
            node.splice(node.begin(), transmitQueue, transmitQueue.begin());
        }
        transmitPending.store(!transmitQueue.empty(), std::memory_order_relaxed);
        transmitLock.clear(std::memory_order_release);
        restore_interrupts(irq);
        if (!node.empty())
        {
            const PendingTransmit &item{node.front()};
            const JsonObjectConst payload{item.payload.as<JsonObjectConst>()};
            if (item.retain)
            {
                transmits[item.source].set(payload);
            }
            for (ExtensionModule *extension : ExtensionsService::getAll())
            {
                extension->onTransmit(payload, item.source);
            }
        }
    }
    else if (sensorsPending)
    {
        readSensors();
    }
}

void DeviceService::handle1()
{
    alive.store(true, std::memory_order_relaxed);
    modes.handle();
    display.flush();
}

uint16_t DeviceService::getSamples()
{
    sleep_us(0b1ULL << 4U);
    adc_fifo_drain();
    adc_run(true);
    uint16_t sum{0U};
    for (uint8_t idx{0U}; idx < samples; ++idx)
    {
        sum += adc_fifo_get_blocking();
    }
    adc_run(false);
    while ((adc_hw->cs & ADC_CS_READY_BITS) == 0U)
    {
        tight_loop_contents();
    }
    adc_fifo_drain();
    return sum;
}

JsonObjectConst DeviceService::getTransmits() { return transmits.as<JsonObjectConst>(); }

bool DeviceService::isAbnormalReset() { return abnormalReset; }

int64_t __time_critical_func(DeviceService::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    auto *self{static_cast<DeviceService *>(user_data)};
    self->sensorsPending = true;
    return 0LL;
}

/**
 * @brief Adds Home Assistant discovery definitions for device controls and temperature.
 *
 * @param discovery JSON document to receive the discovery components.
 * @param unique Prefix used to create unique component identifiers.
 */
void DeviceService::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_temperature")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::device_class].set("temperature");
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::entity_category].set("diagnostic");
        component[HomeAssistant::Abbreviations::name].set("Internal temperature");
        component[HomeAssistant::Abbreviations::platform].set("sensor");
        component[HomeAssistant::Abbreviations::state_class].set("measurement");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::suggested_display_precision].set(1U);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::unit_of_measurement].set(Kortlinje::device::temperature_unit);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.temperature}}");
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_update")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::device_class].set("firmware");
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::entity_category].set("diagnostic");
        component[HomeAssistant::Abbreviations::latest_version_template].set("{{value_json.latest}}");
        component[HomeAssistant::Abbreviations::latest_version_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::name].set("Firmware");
        component[HomeAssistant::Abbreviations::platform].set("update");
        component[HomeAssistant::Abbreviations::release_url].set(
            "https://github.com/VIPnytt/Kortlinje/releases/latest");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::title].set("Kortlinje");
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.version}}");
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_vsys")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::device_class].set("voltage");
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::entity_category].set("diagnostic");
        component[HomeAssistant::Abbreviations::icon].set("mdi:current-dc");
        component[HomeAssistant::Abbreviations::name].set("System voltage");
        component[HomeAssistant::Abbreviations::platform].set("sensor");
        component[HomeAssistant::Abbreviations::state_class].set("measurement");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::suggested_display_precision].set(2U);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::unit_of_measurement].set("V");
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.voltage}}");
    }
}

void DeviceService::readSensors()
{
    if (!ButtonExtension::tryAcquireAdc())
    {
        return;
    }
    sensorsPending = false;
    adc_set_clkdiv(0.F);
    adc_fifo_setup(true, false, 0U, false, false);
    adc_set_temp_sensor_enabled(true);
    adc_select_input(4U);
    const uint16_t sumTemperature{getSamples()};
    adc_set_temp_sensor_enabled(false);
    voltage = readVsys();
    ButtonExtension::releaseAdc();
    const float _temperature{static_cast<float>(sumTemperature) *
                             (3.3F / static_cast<float>(samples * ((0b1U << 12U) - 1U)))};
    if constexpr (Kortlinje::device::temperature_unit == "°C")
    {
        temperature = 27.F - ((_temperature - .706F) * (1.F / 1.721e-3F));
    }
    else if constexpr (Kortlinje::device::temperature_unit == "°F")
    {
        temperature = 80.6F - ((_temperature - .706F) * (1.8F / 1.721e-3F));
    }
    else
    {
        temperature = 300.15F - ((_temperature - .706F) * (1.F / 1.721e-3F));
    }
    transmit();
    add_alarm_in_us(0b1ULL << 29U, &onAlarm, this, true);
}

float DeviceService::readVsys()
{
    adc_set_clkdiv(0.F);
    adc_fifo_setup(true, false, 0U, false, false);
    cyw43_thread_enter();
    adc_gpio_init(29U);
    adc_select_input(3U);
    const uint16_t sumVsys{getSamples()};
    cyw43_thread_exit();
    return static_cast<float>(sumVsys) * (9.9F / static_cast<float>(samples * ((0b1U << 12U) - 1U)));
}

void DeviceService::receive(JsonObjectConst payload, std::string_view source, std::string_view destination)
{
    if (ConnectivityService::name == destination)
    {
        ConnectivityService::onReceive(payload, source);
        return;
    }
    if (DisplayService::name == destination)
    {
        DisplayService::onReceive(payload, source);
        return;
    }
    if (ModesService::name == destination)
    {
        ModesService::onReceive(payload, source);
        return;
    }
    ExtensionModule *_extension{ExtensionsService::getExtension(destination)};
    if (_extension != nullptr)
    {
        _extension->onReceive(payload, source);
        return;
    }
    ModeModule *mode{ModesService::getMode()};
    if (mode != nullptr && mode->name == destination)
    {
        mode->onReceive(payload, source);
        return;
    }
    const std::unique_ptr<ModeModule> _mode{ModesService::getMode(destination)};
    if (_mode != nullptr)
    {
        _mode->onReceive(payload, source);
    }
}

void DeviceService::release()
{
    if (abnormalReset || !ConnectivityService::isConnected())
    {
        return;
    }
    std::string location{};
    if (HttpHandler::head("https://github.com/VIPnytt/Kortlinje/releases/latest", location) == 302)
    {
        constexpr std::string_view tagMarker{"/releases/tag/"};
        std::string_view view{location};
        if (const size_t pos{view.find(tagMarker)}; pos != std::string_view::npos)
        {
            view.remove_prefix(pos + tagMarker.size());
            if (view.starts_with('v'))
            {
                view.remove_prefix(1U);
            }
            latest = view;
        }
    }
}

void DeviceService::transmit()
{
    JsonDocument doc{};
    if (!latest.empty())
    {
        doc["latest"].set(latest);
    }
    doc["name"].set(Kortlinje::device::name);
    doc["repository"].set("https://github.com/VIPnytt/Kortlinje");
    doc["temperature"].set(temperature);
    doc["version"].set(Kortlinje::version);
    doc["voltage"].set(voltage);
    transmit(doc.as<JsonObjectConst>(), name);
}

void DeviceService::transmit(JsonObjectConst payload, std::string_view source, bool retain)
{
    std::list<PendingTransmit> node{};
    PendingTransmit &item{node.emplace_back()};
    item.payload.set(payload);
    item.source = source;
    item.retain = retain;
    const uint32_t irq{save_and_disable_interrupts()};
    while (transmitLock.test_and_set(std::memory_order_acquire))
    {
        tight_loop_contents();
    }
    transmitQueue.splice(transmitQueue.end(), node);
    transmitPending.store(true, std::memory_order_release);
    transmitLock.clear(std::memory_order_release);
    restore_interrupts(irq);
}
