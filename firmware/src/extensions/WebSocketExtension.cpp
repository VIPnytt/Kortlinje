#include "extensions/WebSocketExtension.h"

#include "extensions/WebUiExtension.h"
#include "services/DeviceService.h"

#include <string>

void WebSocketExtension::begin()
{
    socket.onConnect(&onConnect);
    socket.onMessage(&onMessage);
    socket.begin();
}

void WebSocketExtension::handle() { socket.handle(); }

void WebSocketExtension::onConnect(uint8_t clientId)
{
    const JsonObjectConst transmits{DeviceService::getTransmits()};
    std::string message{};
    message.reserve(measureJson(transmits));
    serializeJson(transmits, message);
    static_cast<void>(socket.sendText(clientId, message));
    WebUiExtension::render = true;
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
    if (socket.count() == 0U)
    {
        return;
    }
    JsonDocument doc{};
    doc[source].set(payload);
    std::string message{};
    message.reserve(measureJson(doc));
    serializeJson(doc, message);
    static_cast<void>(socket.textAll(message));
}

WebSocketHandler &WebSocketExtension::server() { return socket; }
