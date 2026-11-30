#include "extensions/MirrorExtension.h"

#include "constants/HomeAssistant.h"
#include "extensions/MqttExtension.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <array>
#include <span>
#include <string>

/**
 * @brief Broadcasts the initial inactive state on boot.
 */
void MirrorExtension::begin() { transmit(); }

/**
 * @brief Packs and broadcasts the 1-bit display frame over DDP when dirty.
 */
void MirrorExtension::handle()
{
    if (streaming && render && tick)
    {
        tick = false;
        std::array<uint8_t, 10U + Display::grid::bytes> ddp{
            (0b1U << 6U) | 0b1U,
            0U,
            (0b100U << 3U) | 0b1U,
            1U,
            0U,
            0U,
            0U,
            0U,
            static_cast<uint8_t>((Display::grid::bytes >> 8U) & 0xFFU),
            static_cast<uint8_t>(Display::grid::bytes & 0xFFU),
        };
        render = false;
        std::ranges::copy(DisplayService::getFrame(), ddp.begin() + 10U);
        if (udp.write(ddp.data(), ddp.size()) != ddp.size())
        {
            ++interval;
            render = true;
        }
        alarmId = add_alarm_in_us(interval, &onAlarm, this, true);
    }
}

bool MirrorExtension::isStreaming() const { return streaming; }

/**
 * @brief Enables or disables UDP broadcast mirroring on DDP port 4048.
 *
 * @param stream True to start mirroring, false to stop.
 */
void MirrorExtension::setStream(bool stream)
{
    if (stream == streaming)
    {
        return;
    }
    if (stream && udp.connect(&addr, 4'048U))
    {
        streaming = true;
        render = true;
        tick = true;
    }
    else
    {
        const alarm_id_t _alarmId{alarmId};
        if (_alarmId > 0L)
        {
            alarmId = 0L;
            cancel_alarm(_alarmId);
        }
        udp.close();
        streaming = false;
        tick = false;
    }
    transmit();
}

int64_t __time_critical_func(MirrorExtension::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    auto *self{static_cast<MirrorExtension *>(user_data)};
    self->tick = true;
    self->alarmId = 0L;
    return 0LL;
}

/**
 * @brief Adds Home Assistant switch discovery configuration for the playlist.
 *
 * @param discovery JSON document receiving the discovery configuration.
 * @param unique Unique identifier prefix for the Home Assistant entity.
 */
void MirrorExtension::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    constexpr std::string_view id{std::define_static_string(std::string{name} + "_stream")};
    JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
    component[HomeAssistant::Abbreviations::command_template].set(R"({"stream":{{value}}})");
    component[HomeAssistant::Abbreviations::command_topic].set(
        std::define_static_string(std::string{stateTopic} + "/set"));
    component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
    component[HomeAssistant::Abbreviations::icon].set("mdi:mirror-rectangle");
    component[HomeAssistant::Abbreviations::name].set(name);
    component[HomeAssistant::Abbreviations::payload_off].set("false");
    component[HomeAssistant::Abbreviations::payload_on].set("true");
    component[HomeAssistant::Abbreviations::platform].set("switch");
    component[HomeAssistant::Abbreviations::state_off].set("False");
    component[HomeAssistant::Abbreviations::state_on].set("True");
    component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
    component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
    component[HomeAssistant::Abbreviations::value_template].set("{{value_json.stream}}");
}

void MirrorExtension::onReceive(JsonObjectConst payload, std::string_view source)
{
    if (payload["stream"].is<bool>())
    {
        setStream(payload["stream"].as<bool>());
    }
}

void MirrorExtension::onTransmit(JsonObjectConst payload, std::string_view source)
{
    if (streaming && source == DisplayService::name && payload["power"].is<bool>() && !payload["power"].as<bool>())
    {
        render = false;
        constexpr std::array<uint8_t, 10U + Display::grid::bytes> ddp{
            (0b1U << 6U) | 0b1U,
            0U,
            (0b100U << 3U) | 0b1U,
            1U,
            0U,
            0U,
            0U,
            0U,
            static_cast<uint8_t>((Display::grid::bytes >> 8U) & 0xFFU),
            static_cast<uint8_t>(Display::grid::bytes & 0xFFU),
        };
        udp.write(ddp.data(), ddp.size());
    }
}

void MirrorExtension::transmit()
{
    JsonDocument doc{};
    doc["stream"].set(streaming);
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
