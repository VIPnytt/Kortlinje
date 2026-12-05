#pragma once

#include "modules/ExtensionModule.h"

#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFiClient.h>
#include <array>
#include <string_view>

class EventStreamExtension final : public ExtensionModule
{
private:
    static inline std::array<WiFiClient, 4U> clients{};

    static void writeEvent(WiFiClient &client, std::string_view event, std::string_view json);

    [[nodiscard]] static bool drainHeaders(WiFiClient &client);

    [[nodiscard]] static WebServer::ClientFuture onHook(const String &method, const String &url, WiFiClient *client,
                                                        WebServer::ContentTypeFunction);

public:
    static constexpr std::string_view name{"Event stream"};

    explicit EventStreamExtension() : ExtensionModule(name) {}

    void begin() override;
    void onTransmit(JsonObjectConst payload, std::string_view source) override;
};
