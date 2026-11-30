#pragma once

#include "handlers/WebSocketHandler.h"
#include "modules/ExtensionModule.h"

#include <ArduinoJson.h>
#include <span>
#include <string_view>

class WebSocketExtension final : public ExtensionModule
{
private:
    static inline WebSocketHandler socket{81U};

    static void onConnect(uint8_t clientId);
    static void onMessage(uint8_t clientId, bool isBinary, std::span<const uint8_t> payload);

public:
    static constexpr std::string_view name{"WebSocket"};

    explicit WebSocketExtension() : ExtensionModule(name) {}

    void begin() override;
    void handle() override;
    void onTransmit(JsonObjectConst payload, std::string_view source);

    [[nodiscard]] static WebSocketHandler &server();
};
