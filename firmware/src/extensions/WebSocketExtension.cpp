#include "extensions/WebSocketExtension.h"

#include "services/DeviceService.h"
#include "services/WebServerService.h"

#include <string>

void WebSocketExtension::begin()
{
    WebServerService::socket.onConnect(&onConnect);
    WebServerService::socket.onMessage(&onMessage);
}

void WebSocketExtension::handle()
{
    if (render && pending && WebServerService::socket.hasClients())
    {
        pending = false;
        const auto frame{DisplayService::getFrame()};
        render = false;
        if (!WebServerService::socket.binaryAll(frame))
        {
            ++interval;
            render = true;
        }
        add_alarm_in_us(interval, &onAlarm, this, true);
    }
}

int64_t __time_critical_func(WebSocketExtension::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    auto *self{static_cast<WebSocketExtension *>(user_data)};
    self->pending = true;
    return 0LL;
}

void WebSocketExtension::onConnect(uint8_t clientId)
{
    const JsonObjectConst transmits{DeviceService::getTransmits()};
    std::string message{};
    message.reserve(measureJson(transmits));
    serializeJson(transmits, message);
    static_cast<void>(WebServerService::socket.sendText(clientId, message));
    render = true;
}

void WebSocketExtension::onMessage(uint8_t clientId, bool isBinary, std::span<const uint8_t> payload)
{
    static_cast<void>(clientId);
    if (isBinary)
    {
        return;
    }
    JsonDocument doc{};
    if (deserializeJson(doc, payload.data(), payload.size()) == DeserializationError::Code::Ok &&
        doc.is<JsonObjectConst>())
    {
        for (const JsonPairConst pair : doc.as<JsonObjectConst>())
        {
            if (pair.value().is<JsonObjectConst>())
            {
                DeviceService::receive(
                    pair.value().as<JsonObjectConst>(), name, std::string_view{pair.key().c_str(), pair.key().size()});
            }
        }
    }
}

void WebSocketExtension::onTransmit(JsonObjectConst payload, std::string_view source)
{
    if (!WebServerService::socket.hasClients())
    {
        return;
    }
    JsonDocument doc{};
    doc[source].set(payload);
    std::string message{};
    message.reserve(measureJson(doc));
    serializeJson(doc, message);
    static_cast<void>(WebServerService::socket.textAll(message));
}
