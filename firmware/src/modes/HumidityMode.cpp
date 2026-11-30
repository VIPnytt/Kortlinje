#include "modes/HumidityMode.h"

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

void HumidityMode::handle()
{
    if (pending || tick)
    {
        tick = false;
        const KortlinjeFont font{};
        DisplayService::fillFrame(false);
        TextHandler(std::format("{}%", static_cast<uint8_t>(humidity)), font).draw();
        if (pending)
        {
            pending = false;
            transmit();
        }
    }
}

void HumidityMode::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    constexpr std::string_view id{std::define_static_string(std::string{name} + "_humidity")};
    JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
    component[HomeAssistant::Abbreviations::command_template].set(R"({"humidity":{{value}}})");
    component[HomeAssistant::Abbreviations::command_topic].set(
        std::define_static_string(std::string{stateTopic} + "/set"));
    component[HomeAssistant::Abbreviations::device_class].set("humidity");
    component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
    component[HomeAssistant::Abbreviations::entity_category].set("config");
    component[HomeAssistant::Abbreviations::icon].set("mdi:water-percent");
    component[HomeAssistant::Abbreviations::min].set(0U);
    component[HomeAssistant::Abbreviations::mode].set("box");
    component[HomeAssistant::Abbreviations::name].set(name);
    component[HomeAssistant::Abbreviations::platform].set("number");
    component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
    component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
    component[HomeAssistant::Abbreviations::unit_of_measurement].set("%");
    component[HomeAssistant::Abbreviations::value_template].set("{{value_json.humidity}}");
}

void HumidityMode::onReceive(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(source);
    if (payload["humidity"].is<uint8_t>())
    {
        set(payload["humidity"].as<uint8_t>());
    }
    else if (payload["humidity"].is<float>())
    {
        set(payload["humidity"].as<float>());
    }
}

void HumidityMode::set(uint8_t _humidity)
{
    if (_humidity != humidity)
    {
        humidity = _humidity;
        pending = true;
    }
}

void HumidityMode::set(float _humidity) { set(static_cast<uint8_t>(std::lroundf(_humidity))); }

void HumidityMode::transmit()
{
    JsonDocument doc{};
    doc["humidity"].set(static_cast<uint8_t>(humidity));
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
