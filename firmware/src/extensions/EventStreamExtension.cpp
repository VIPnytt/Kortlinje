#include "extensions/EventStreamExtension.h"

#include "services/DeviceService.h"
#include "services/WebServerService.h"

#include <cstddef>
#include <pico/time.h>
#include <string>

void EventStreamExtension::begin() { WebServerService::http.addHook(&onHook); }

bool EventStreamExtension::drainHeaders(WiFiClient &client)
{
    bool lineEmpty{true};
    const absolute_time_t deadline{make_timeout_time_us(0b1ULL << 16U)};
    while (client.connected() && !time_reached(deadline))
    {
        if (!client.available())
        {
            tight_loop_contents();
            continue;
        }
        const int byte{client.read()};
        if (byte == '\n')
        {
            if (lineEmpty)
            {
                return true;
            }
            lineEmpty = true;
        }
        else if (byte != '\r')
        {
            lineEmpty = false;
        }
    }
    return false;
}

WebServer::ClientFuture EventStreamExtension::onHook(const String &method, const String &url, WiFiClient *client,
                                                     WebServer::ContentTypeFunction)
{
    if (method != "GET" || url != "/events")
    {
        return WebServer::CLIENT_REQUEST_CAN_CONTINUE;
    }
    if (client == nullptr || !drainHeaders(*client))
    {
        return WebServer::CLIENT_MUST_STOP;
    }
    constexpr std::string_view responseHeaders{"HTTP/1.1 200 OK\r\n"
                                               "Content-Type: text/event-stream\r\n"
                                               "Cache-Control: no-cache\r\n"
                                               "Connection: keep-alive\r\n"
                                               "\r\n"};
    for (WiFiClient &slot : clients)
    {
        if (!slot.connected())
        {
            slot = *client;
            slot.setNoDelay(true);
            slot.write(responseHeaders.data(), responseHeaders.size());
            std::string message{};
            for (const JsonPairConst pair : DeviceService::getTransmits())
            {
                if (!pair.value().is<JsonObjectConst>())
                {
                    continue;
                }
                message.reserve(measureJson(pair.value().as<JsonObjectConst>()));
                serializeJson(pair.value().as<JsonObjectConst>(), message);
                writeEvent(slot, pair.key().c_str(), message);
                message.clear();
            }
            return WebServer::CLIENT_IS_GIVEN;
        }
    }
    constexpr std::string_view serviceUnavailable{"HTTP/1.1 503 Service Unavailable\r\n"
                                                  "Connection: close\r\n"
                                                  "\r\n"};
    client->write(serviceUnavailable.data(), serviceUnavailable.size());
    return WebServer::CLIENT_MUST_STOP;
}

void EventStreamExtension::onTransmit(JsonObjectConst payload, std::string_view source)
{
    std::string message{};
    for (WiFiClient &slot : clients)
    {
        if (!slot.connected())
        {
            continue;
        }
        if (message.empty())
        {
            message.reserve(measureJson(payload));
            serializeJson(payload, message);
        }
        writeEvent(slot, source, message);
    }
}

void EventStreamExtension::writeEvent(WiFiClient &client, std::string_view event, std::string_view json)
{
    constexpr std::string_view eventPrefix{"event: "};
    constexpr std::string_view dataPrefix{"\ndata: "};
    constexpr std::string_view suffix{"\n\n"};
    const size_t needed{eventPrefix.size() + event.size() + dataPrefix.size() + json.size() + suffix.size()};
    const int available{client.availableForWrite()};
    if (!client.connected() || available < 0 || static_cast<size_t>(available) < needed)
    {
        return;
    }
    client.write(eventPrefix.data(), eventPrefix.size());
    client.write(event.data(), event.size());
    client.write(dataPrefix.data(), dataPrefix.size());
    client.write(json.data(), json.size());
    client.write(suffix.data(), suffix.size());
}
