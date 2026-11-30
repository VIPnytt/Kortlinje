#include "modes/TemperatureMode.h"

#include "constants/HomeAssistant.h"
#include "extensions/MqttExtension.h"
#include "fonts/KortlinjeFont.h"
#include "handlers/TextHandler.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <cmath>
#include <format>
#include <meta>
#include <string>
#include <string_view>

void TemperatureMode::handle()
{
    if (pending || tick)
    {
        tick = false;
        const KortlinjeFont font{};
        if constexpr (Kortlinje::device::temperature_unit == "°C")
        {
            const int16_t value{static_cast<int16_t>(temperature)};
            const int absValue{value < 0 ? -value : value};
            DisplayService::fillFrame(false);
            TextHandler(std::format("{}{}.{}°C", value < 0 ? "-" : "", absValue / 10, absValue % 10), font).draw();
        }
        else
        {
            DisplayService::fillFrame(false);
            TextHandler(std::format(std::define_static_string(std::string{"{}"} + Kortlinje::device::temperature_unit),
                                    static_cast<int16_t>(temperature)),
                        font)
                .draw();
        }
        if (pending)
        {
            pending = false;
            transmit();
        }
    }
}

void TemperatureMode::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    constexpr std::string_view id{std::define_static_string(std::string{name} + "_temperature")};
    JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
    component[HomeAssistant::Abbreviations::command_template].set(R"({"temperature":{{value}}})");
    component[HomeAssistant::Abbreviations::command_topic].set(
        std::define_static_string(std::string{stateTopic} + "/set"));
    component[HomeAssistant::Abbreviations::device_class].set("temperature");
    component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
    component[HomeAssistant::Abbreviations::entity_category].set("config");
    component[HomeAssistant::Abbreviations::icon].set("mdi:thermometer");
    if constexpr (Kortlinje::device::temperature_unit == "°C")
    {
        component[HomeAssistant::Abbreviations::max].set(99.9F);
        component[HomeAssistant::Abbreviations::min].set(-19.9F);
    }
    else
    {
        component[HomeAssistant::Abbreviations::max].set(9'999U);
        component[HomeAssistant::Abbreviations::min].set(-999);
    }
    component[HomeAssistant::Abbreviations::mode].set("box");
    component[HomeAssistant::Abbreviations::name].set(name);
    component[HomeAssistant::Abbreviations::platform].set("number");
    component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
    if constexpr (Kortlinje::device::temperature_unit == "°C")
    {
        component[HomeAssistant::Abbreviations::step].set(.1F);
    }
    component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
    component[HomeAssistant::Abbreviations::unit_of_measurement].set(Kortlinje::device::temperature_unit);
    component[HomeAssistant::Abbreviations::value_template].set("{{value_json.temperature}}");
}

void TemperatureMode::onReceive(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(source);
    if constexpr (Kortlinje::device::temperature_unit == "°C")
    {
        if (payload["temperature"].is<int16_t>())
        {
            set(payload["temperature"].as<int16_t>());
        }
        else if (payload["temperature"].is<float>())
        {
            set(payload["temperature"].as<float>());
        }
    }
    else
    {
        if (payload["temperature"].is<int16_t>())
        {
            set(payload["temperature"].as<int16_t>());
        }
        else if (payload["temperature"].is<float>())
        {
            set(payload["temperature"].as<float>());
        }
    }
}

void TemperatureMode::set(int16_t _temperature)
{
    if constexpr (Kortlinje::device::temperature_unit == "°C")
    {
        const int16_t value{static_cast<int16_t>(_temperature * 10)};
        if (value != temperature)
        {
            temperature = value;
            pending = true;
        }
    }
    else
    {
        if (_temperature != temperature)
        {
            temperature = _temperature;
            pending = true;
        }
    }
}

void TemperatureMode::set(float _temperature)
{
    if constexpr (Kortlinje::device::temperature_unit == "°C")
    {
        const int16_t value{static_cast<int16_t>(std::lroundf(_temperature * 10.0F))};
        if (value != temperature)
        {
            temperature = value;
            pending = true;
        }
    }
    else
    {
        set(static_cast<int16_t>(std::lroundf(_temperature)));
    }
}

void TemperatureMode::transmit()
{
    JsonDocument doc{};
    if constexpr (Kortlinje::device::temperature_unit == "°C")
    {
        doc["temperature"].set(static_cast<float>(temperature) / 10.0F);
    }
    else
    {
        doc["temperature"].set(static_cast<int16_t>(temperature));
    }
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
