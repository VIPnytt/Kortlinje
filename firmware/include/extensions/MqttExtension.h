#pragma once

#include "constants/Kortlinje.h"
#include "constants/secrets.h"
#include "modules/ExtensionModule.h"

#include <WiFiClass.h>
#include <WiFiClient.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <pico/time.h>
#include <string>
#include <string_view>

extern "C"
{
#include <lwmqtt.h>
}

class WiFiClient;

class MqttExtension final : public ExtensionModule
{
public:
    static constexpr std::string_view name{"MQTT"};
    static constexpr std::string_view topicPrefix{
        std::define_static_string(std::string{"kortlinje/"} + Kortlinje::device::hostname + "/")};

    explicit MqttExtension() : ExtensionModule(name) {}

    void begin() override;
    void handle() override;
    void onTransmit(JsonObjectConst payload, std::string_view source) override;

    static void disconnect();

    [[nodiscard]] static bool isConnected();

private:
    static constexpr std::string_view availabilityTopic{
        std::define_static_string(std::string{topicPrefix} + "availability")};
    static constexpr std::string_view commandTopic{std::define_static_string(std::string{topicPrefix} + "+/set")};

    static constexpr uint16_t keepAliveSeconds{0b1U << 5U};
    static constexpr uint32_t commandTimeoutMs{0b1U << 10U};

    static inline bool connected{false};
    static inline bool discovered{false};
    static inline volatile bool tick{true};

    static inline std::array<uint8_t, 0b1U << 8U> readBuffer{};
    static inline std::array<uint8_t, 0b1U << 8U> writeBuffer{};

    static inline uint64_t commandTimer{0ULL};
    static inline uint64_t keepAliveTimer{0ULL};

    static inline lwmqtt_client_t client{};

    static inline WiFiClient net{};

    static void closeConnection();
    static void discover();
    static void onMessage(lwmqtt_client_t *mqttClient, void *reference, lwmqtt_string_t topicString,
                          lwmqtt_message_t message);
    static void onTimerSet(void *reference, uint32_t timeoutMs);

    [[nodiscard]] static bool publishMessage(std::string_view topic, std::string_view payload, bool retained,
                                             lwmqtt_qos_t qos);

    [[nodiscard]] static int32_t onTimerGet(void *reference);

    [[nodiscard]] static int64_t onAlarm(alarm_id_t id, void *user_data);

    [[nodiscard]] static lwmqtt_err_t onNetworkRead(void *reference, uint8_t *buffer, size_t length, size_t *readBytes,
                                                    uint32_t timeoutMs);
    [[nodiscard]] static lwmqtt_err_t onNetworkWrite(void *reference, uint8_t *buffer, size_t length,
                                                     size_t *writtenBytes, uint32_t timeoutMs);

    [[nodiscard]] static lwmqtt_string_t makeString(std::string_view text) noexcept;

    [[nodiscard]] static std::string formatMac(const std::array<uint8_t, 6U> &mac);
};
