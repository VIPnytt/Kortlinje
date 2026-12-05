#pragma once

#include "constants/secrets.h"
#include "handlers/BtHomeHandler.h"
#include "modules/ServiceModule.h"

#include <ArduinoJson.h>
#include <DNSServer.h>
#include <WiFiMulti.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <pico/time.h>
#include <string>
#include <string_view>

class ConnectivityService final : public ServiceModule
{
public:
    static constexpr std::string_view name{"Connectivity"};

    explicit ConnectivityService() : ServiceModule(name) {};

    void begin();
    void handle();

    static void advertise(uint8_t humidity, int16_t temperatureC);
    static void onHomeAssistant(JsonDocument &discovery, std::string_view unique);
    static void onReceive(JsonObjectConst payload, std::string_view source);
    static void onTimeOfDay();

private:
    bool dnsRunning{false};
    bool mdns{false};
    static inline bool pendingAdvertise{false};
    static inline bool pendingConnect{false};
    static inline bool pendingScan{false};
    static inline volatile bool pendingTime{false};
    bool routable{false};
    bool scanning{false};
    volatile bool tick{false};

    int32_t rssi{0};

    static inline std::string pendingPsk{};
    static inline std::string pendingSsid{};

    static inline std::array<uint8_t, BtHomeHandler::advSize> btHome{BtHomeHandler::makeAdvData()};

    DNSServer dns{};

    WiFiMulti multi{};

    void connect(std::string_view ssid, std::string_view key);
    void initHotspot();
    void initStation();
    void onDisconnected();
    void onRoutable();
    void onScan(int8_t count);
    void transmit();

    [[nodiscard]] static int64_t onAlarm(alarm_id_t alarmId, void *user_data);
};
