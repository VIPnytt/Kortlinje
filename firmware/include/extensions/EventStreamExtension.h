#pragma once

#include "modules/ExtensionModule.h"
#include "services/WebServerService.h"

#include <ArduinoJson.h>
#include <array>
#include <string>
#include <string_view>

class EventStreamExtension final : public ExtensionModule
{
private:
    static inline std::array<WebServerService::RawSocket, 2U> clients{};

    static void closeSocket(WebServerService::RawSocket &slot);
    static void formatEvent(std::string &out, std::string_view event, JsonObjectConst payload);
    static void onGet(WebServerService::Request &request);
    static void onTcpErr(void *arg, err_t err);
    static void writeEvent(WebServerService::RawSocket &slot, std::string_view frame);

    [[nodiscard]] static err_t onTcpRecv(void *arg, tcp_pcb *tpcb, pbuf *p, err_t err);

public:
    static constexpr std::string_view name{"Event stream"};

    explicit EventStreamExtension() : ExtensionModule(name) {}

    void begin() override;
    void onTransmit(JsonObjectConst payload, std::string_view source) override;
};
