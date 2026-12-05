#pragma once

#include "modules/ServiceModule.h"
#include "services/ConnectivityService.h"
#include "services/DisplayService.h"
#include "services/ExtensionsService.h"
#include "services/FontsService.h"
#include "services/ModesService.h"
#include "services/WebServerService.h"

#include <ArduinoJson.h>
#include <RP2040Support.h>
#include <atomic>
#include <list>
#include <pico/time.h>
#include <string>

class DeviceService final : public ServiceModule
{
public:
    static constexpr std::string_view name{"Device"};

    static constexpr std::array<RP2040::resetReason_t, 3U> resetAbnormalities{
        RP2040::resetReason_t::BROWNOUT_RESET,
        RP2040::resetReason_t::GLITCH_RESET,
        RP2040::resetReason_t::WDT_RESET,
    };

    explicit DeviceService() : ServiceModule(name) {};

    void begin0();
    void begin1();
    void handle0();
    void handle1();

    static void onHomeAssistant(JsonDocument &discovery, std::string_view unique);
    static void receive(JsonObjectConst payload, std::string_view source, std::string_view destination);
    static void transmit(JsonObjectConst payload, std::string_view source, bool retain = true);

    [[nodiscard]] static float readVsys();

    [[nodiscard]] static JsonObjectConst getTransmits();

private:
    struct PendingTransmit
    {
        JsonDocument payload{};
        std::string_view source{};
        bool retain{true};
    };

    static constexpr uint8_t samples{(0b1U << 16U) / (0b1U << ADC_RESOLUTION)};

    volatile bool sensorsPending{true};

    float temperature{0.F};

    float voltage{0.F};

    std::atomic<bool> alive{false};

    static inline std::atomic<bool> transmitPending{false};

    static inline std::atomic_flag transmitLock{};

    repeating_timer_t timer{};

    std::string latest{};

    ConnectivityService connectivity{};

    DisplayService display{};

    ExtensionsService extensions{};

    FontsService fonts{};

    static inline JsonDocument transmits{};

    static inline std::list<PendingTransmit> transmitQueue{};

    ModesService modes{};

    WebServerService webServer{};

    void readSensors();
    void release();
    void transmit();

    [[nodiscard]] static uint16_t getSamples();

    [[nodiscard]] static int64_t onAlarm(alarm_id_t id, void *user_data);
};
