#pragma once

#include "handlers/WebSocketHandler.h"
#include "modules/ExtensionModule.h"

#include <ArduinoJson.h>
#include <span>
#include <string_view>

class WebSocketExtension final : public ExtensionModule
{
private:
    volatile bool pending{true};

    static inline uint64_t interval{0b1ULL << 16U};

    static void onConnect(uint8_t clientId);
    static void onMessage(uint8_t clientId, bool isBinary, std::span<const uint8_t> payload);

    [[nodiscard]] static int64_t onAlarm(alarm_id_t id, void *user_data);

public:
    static constexpr std::string_view name{"WebSocket"};

    explicit WebSocketExtension() : ExtensionModule(name) {}

    static inline bool render{false};

    void begin() override;
    void handle() override;
    void onTransmit(JsonObjectConst payload, std::string_view source) override;
};
