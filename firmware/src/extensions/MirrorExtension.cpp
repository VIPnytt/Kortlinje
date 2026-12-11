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
        if (!send(ddp))
        {
            ++interval;
            render = true;
        }
        add_alarm_in_us(interval, &onAlarm, this, true);
    }
}

bool MirrorExtension::isStreaming() const { return streaming; }

int64_t __time_critical_func(MirrorExtension::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    auto *self{static_cast<MirrorExtension *>(user_data)};
    self->tick = true;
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
        static_cast<void>(send(ddp));
    }
}

bool MirrorExtension::send(std::span<const uint8_t> data)
{
    if (pcb == nullptr)
    {
        return false;
    }
    const auto length{static_cast<uint16_t>(data.size())};
    pbuf *p{pbuf_alloc(pbuf_layer::PBUF_TRANSPORT, length, pbuf_type::PBUF_RAM)};
    if (p == nullptr)
    {
        return false;
    }
    const bool ok{pbuf_take(p, data.data(), length) == err_enum_t::ERR_OK && udp_send(pcb, p) == err_enum_t::ERR_OK};
    pbuf_free(p);
    return ok;
}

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
    if (stream)
    {
        pcb = udp_new_ip_type(lwip_ip_addr_type::IPADDR_TYPE_V4);
        if (pcb != nullptr)
        {
            ip_set_option(pcb, SOF_BROADCAST);
            if (udp_connect(pcb, &addr, 4'048U) == err_enum_t::ERR_OK)
            {
                streaming = true;
                render = true;
                tick = true;
                transmit();
                return;
            }
            udp_remove(pcb);
            pcb = nullptr;
        }
    }
    else if (pcb != nullptr)
    {
        udp_remove(pcb);
        pcb = nullptr;
    }
    streaming = false;
    tick = false;
    transmit();
}

void MirrorExtension::transmit()
{
    JsonDocument doc{};
    doc["stream"].set(streaming);
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
