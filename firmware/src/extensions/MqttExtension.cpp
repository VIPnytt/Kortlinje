#include "extensions/MqttExtension.h"

#include "constants/HomeAssistant.h"
#include "services/ConnectivityService.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"
#include "services/ExtensionsService.h"
#include "services/ModesService.h"

#include <BluetoothLock.h>
#include <algorithm>
#include <array>
#include <btstack.h>
#include <cstdint>
#include <cstring>
#include <format>
#include <string>
#include <vector>

extern "C"
{
#include <lwmqtt.h>
}

/**
 * @brief Configures the LWMQTT client, buffers, transport, and timers.
 */
void MqttExtension::begin()
{
    if constexpr (!Kortlinje::mqtt::host.empty())
    {
        net.setNoDelay(true);
        lwmqtt_init(&client, writeBuffer.data(), writeBuffer.size(), readBuffer.data(), readBuffer.size());
        lwmqtt_set_network(&client, &net, &onNetworkRead, &onNetworkWrite);
        lwmqtt_set_timers(&client, &keepAliveTimer, &commandTimer, &onTimerSet, &onTimerGet);
        lwmqtt_set_callback(&client, nullptr, &onMessage);
    }
}

/**
 * @brief Services active MQTT traffic or attempts broker reconnection on alarm cooldown.
 */
void MqttExtension::handle()
{
    if constexpr (!Kortlinje::mqtt::host.empty())
    {
        if (connected)
        {
            const int available{net.available()};
            if (!net.connected() && available <= 0)
            {
                closeConnection();
                return;
            }
            if (available > 0)
            {
                if (lwmqtt_yield(&client, static_cast<size_t>(available), commandTimeoutMs) !=
                    lwmqtt_err_t::LWMQTT_SUCCESS)
                {
                    closeConnection();
                    return;
                }
            }
            if (lwmqtt_keep_alive(&client, commandTimeoutMs) != lwmqtt_err_t::LWMQTT_SUCCESS)
            {
                closeConnection();
            }
        }
        else if (tick && WiFi.isConnected())
        {
            tick = false;
            add_alarm_in_us(0b1ULL << 26U, &onAlarm, this, true);
            if (!net.connect(Kortlinje::mqtt::host.data(), 1'883U))
            {
                closeConnection();
                return;
            }
            lwmqtt_connect_options_t options{};
            options.keep_alive = keepAliveSeconds;
            options.clean_session = false;
            options.client_id = makeString(Kortlinje::device::hostname);
            if constexpr (!Kortlinje::mqtt::username.empty())
            {
                options.username = makeString(Kortlinje::mqtt::username);
            }
            if constexpr (!Kortlinje::mqtt::password.empty())
            {
                options.password = makeString(Kortlinje::mqtt::password);
            }
            lwmqtt_will_t will{};
            will.topic = makeString(availabilityTopic);
            will.qos = lwmqtt_qos_t::LWMQTT_QOS1;
            will.retained = true;
            const lwmqtt_err_t connectError{lwmqtt_connect(&client, &options, &will, commandTimeoutMs)};
            if (connectError != lwmqtt_err_t::LWMQTT_SUCCESS)
            {
                closeConnection();
                return;
            }
            connected = true;
            const lwmqtt_err_t subscribeError{
                lwmqtt_subscribe_one(&client, makeString(commandTopic), lwmqtt_qos_t::LWMQTT_QOS2, commandTimeoutMs)};
            if (subscribeError != lwmqtt_err_t::LWMQTT_SUCCESS &&
                subscribeError != lwmqtt_err_t::LWMQTT_FAILED_SUBSCRIPTION)
            {
                closeConnection();
                return;
            }
            if (publishMessage(availabilityTopic, "online", true, lwmqtt_qos_t::LWMQTT_QOS1) && !discovered)
            {
                discover();
            }
        }
    }
}

/**
 * @brief Disconnects from the MQTT broker after publishing a retained unavailable status.
 */
void MqttExtension::disconnect()
{
    if constexpr (!Kortlinje::mqtt::host.empty())
    {
        if (connected)
        {
            if (publishMessage(availabilityTopic, {}, true, lwmqtt_qos_t::LWMQTT_QOS1))
            {
                static_cast<void>(lwmqtt_disconnect(&client, commandTimeoutMs));
            }
            closeConnection();
        }
    }
}

/**
 * @brief Reports whether the MQTT session is currently connected.
 *
 * @return True if connected to the broker, false otherwise.
 */
bool MqttExtension::isConnected() { return connected; }

/**
 * @brief Marks the MQTT session disconnected and stops the underlying TCP socket.
 */
void MqttExtension::closeConnection()
{
    connected = false;
    net.stop();
}

/**
 * @brief Builds and publishes the device's Home Assistant MQTT discovery configuration.
 */
void MqttExtension::discover()
{
    std::array<uint8_t, 6U> mac{};
    const std::string unique{std::format("0x{}_", rp2040.getChipID())};
    JsonDocument discovery{};
    ConnectivityService::onHomeAssistant(discovery, unique);
    DeviceService::onHomeAssistant(discovery, unique);
    DisplayService::onHomeAssistant(discovery, unique);
    ModesService::onHomeAssistant(discovery, unique);
    for (ExtensionModule *extension : ExtensionsService::getAll())
    {
        extension->onHomeAssistant(discovery, unique);
    }
    for (const std::string_view modeName : ModesService::getCollection())
    {
        ModesService::getMode(modeName)->onHomeAssistant(discovery, unique);
    }
    JsonObject availability{discovery[HomeAssistant::Abbreviations::availability].to<JsonObject>()};
    availability[HomeAssistant::Abbreviations::payload_not_available].set("");
    availability[HomeAssistant::Abbreviations::topic].set(availabilityTopic);
    JsonObject device{discovery[HomeAssistant::Abbreviations::device].to<JsonObject>()};
    device[HomeAssistant::Abbreviations::Device::configuration_url].set(
        std::define_static_string(std::string{"http://"} + Kortlinje::device::hostname + ".local"));
    {
        BluetoothLock lock{};
        gap_local_bd_addr(mac.data());
    }
    device[HomeAssistant::Abbreviations::Device::connections][0U][0U].set("bluetooth");
    device[HomeAssistant::Abbreviations::Device::connections][0U][1U].set(formatMac(mac));
    WiFi.macAddress(mac.data());
    device[HomeAssistant::Abbreviations::Device::connections][1U][0U].set("mac");
    device[HomeAssistant::Abbreviations::Device::connections][1U][1U].set(formatMac(mac));
    device[HomeAssistant::Abbreviations::Device::hw_version].set(ARDUINO_VARIANT);
    device[HomeAssistant::Abbreviations::Device::identifiers][0U].set(std::format("0x{}", rp2040.getChipID()));
    device[HomeAssistant::Abbreviations::Device::manufacturer].set("IKEA");
    device[HomeAssistant::Abbreviations::Device::model].set("Kortlinje");
    device[HomeAssistant::Abbreviations::Device::name].set(Kortlinje::device::name);
    device[HomeAssistant::Abbreviations::Device::sw_version].set(Kortlinje::version);
    JsonObject origin{discovery[HomeAssistant::Abbreviations::origin].to<JsonObject>()};
    origin[HomeAssistant::Abbreviations::Origin::name].set("Kortlinje");
    origin[HomeAssistant::Abbreviations::Origin::support_url].set("https://github.com/VIPnytt/Kortlinje/discussions");
    origin[HomeAssistant::Abbreviations::Origin::sw_version].set(Kortlinje::version);
    const size_t length{measureJson(discovery)};
    std::vector<char> payload(length + 1U);
    serializeJson(discovery, payload.data(), payload.size());
    net.flush();
    discovered = publishMessage(std::format("homeassistant/device/0x{}/config", rp2040.getChipID()),
                                std::string_view{payload.data(), length},
                                true,
                                lwmqtt_qos_t::LWMQTT_QOS0);
}

std::string MqttExtension::formatMac(const std::array<uint8_t, 6U> &mac)
{
    return std::format(
        "{:02X}:{:02X}:{:02X}:{:02X}:{:02X}:{:02X}", mac[0U], mac[1U], mac[2U], mac[3U], mac[4U], mac[5U]);
}

/**
 * @brief Converts a string view into an LWMQTT length-delimited string descriptor.
 */
lwmqtt_string_t MqttExtension::makeString(std::string_view text) noexcept
{
    return {static_cast<uint16_t>(text.size()), const_cast<char *>(text.data())};
}

/**
 * @brief Hardware alarm ISR that re-enables reconnection attempts after the cooldown window.
 */
int64_t __time_critical_func(MqttExtension::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    static_cast<MqttExtension *>(user_data)->tick = true;
    return 0LL;
}

/**
 * @brief Processes an incoming MQTT message and forwards valid JSON payloads to the device.
 */
void MqttExtension::onMessage(lwmqtt_client_t *mqttClient, void *reference, lwmqtt_string_t topicString,
                              lwmqtt_message_t message)
{
    static_cast<void>(mqttClient);
    static_cast<void>(reference);
    constexpr size_t suffixLength{std::string_view{"/set"}.size()};
    const std::string_view topic{topicString.data, topicString.len};
    if (topic.size() <= topicPrefix.size() + suffixLength)
    {
        return;
    }
    JsonDocument doc{};
    if (deserializeJson(doc, message.payload, message.payload_len) == DeserializationError::Code::Ok)
    {
        DeviceService::receive(doc.as<JsonObjectConst>(),
                               name,
                               topic.substr(topicPrefix.size(), topic.size() - topicPrefix.size() - suffixLength));
    }
}

/**
 * @brief LWMQTT transport callback that reads available bytes from the TCP socket up to a timeout.
 */
lwmqtt_err_t MqttExtension::onNetworkRead(void *reference, uint8_t *buffer, size_t length, size_t *readBytes,
                                          uint32_t timeoutMs)
{
    auto *socket{static_cast<WiFiClient *>(reference)};
    const uint64_t deadlineUs{time_us_64() + (static_cast<uint64_t>(timeoutMs) * 1'000ULL)};
    while (socket->available() == 0)
    {
        if (!socket->connected())
        {
            return lwmqtt_err_t::LWMQTT_NETWORK_FAILED_READ;
        }
        if (time_us_64() >= deadlineUs)
        {
            *readBytes = 0U;
            return lwmqtt_err_t::LWMQTT_SUCCESS;
        }
        yield();
    }
    const int received{socket->read(buffer, length)};
    if (received <= 0)
    {
        return lwmqtt_err_t::LWMQTT_NETWORK_FAILED_READ;
    }
    *readBytes = static_cast<size_t>(received);
    return lwmqtt_err_t::LWMQTT_SUCCESS;
}

/**
 * @brief LWMQTT transport callback that writes bytes to the TCP socket.
 */
lwmqtt_err_t MqttExtension::onNetworkWrite(void *reference, uint8_t *buffer, size_t length, size_t *writtenBytes,
                                           uint32_t timeoutMs)
{
    auto *socket{static_cast<WiFiClient *>(reference)};
    socket->setTimeout(timeoutMs);
    const size_t written{socket->write(buffer, length)};
    if (written == 0U)
    {
        return lwmqtt_err_t::LWMQTT_NETWORK_FAILED_WRITE;
    }
    *writtenBytes = written;
    return lwmqtt_err_t::LWMQTT_SUCCESS;
}

/**
 * @brief LWMQTT timer callback returning remaining milliseconds (or negative overdue milliseconds).
 */
int32_t MqttExtension::onTimerGet(void *reference)
{
    const uint64_t nowUs{time_us_64()};
    const uint64_t deadlineUs{*static_cast<const uint64_t *>(reference)};
    if (nowUs >= deadlineUs)
    {
        const uint64_t overdueMs{(nowUs - deadlineUs) / 1'000ULL};
        return -static_cast<int32_t>(std::min<uint64_t>(overdueMs, static_cast<uint64_t>(INT32_MAX)));
    }
    const uint64_t remainingMs{(deadlineUs - nowUs) / 1'000ULL};
    return static_cast<int32_t>(std::min<uint64_t>(remainingMs, static_cast<uint64_t>(INT32_MAX)));
}

/**
 * @brief LWMQTT timer callback setting a timer deadline from the current microsecond clock.
 */
void MqttExtension::onTimerSet(void *reference, uint32_t timeoutMs)
{
    *static_cast<uint64_t *>(reference) = time_us_64() + (static_cast<uint64_t>(timeoutMs) * 1'000ULL);
}

/**
 * @brief Publishes a device event payload to its MQTT topic.
 *
 * @param payload JSON payload to publish.
 * @param source Device source used to construct the MQTT topic.
 */
void MqttExtension::onTransmit(JsonObjectConst payload, std::string_view source)
{
    if constexpr (!Kortlinje::mqtt::host.empty())
    {
        std::array<char, 0b1U << 6U> topic{};
        if (!connected || source.size() > topic.size() - topicPrefix.size())
        {
            return;
        }
        std::memcpy(topic.data(), topicPrefix.data(), topicPrefix.size());
        std::memcpy(topic.data() + topicPrefix.size(), source.data(), source.size());
        const std::string_view topicView{topic.data(), topicPrefix.size() + source.size()};
        std::array<char, 0b1U << 10U> payloadBuffer{};
        const size_t length{serializeJson(payload, payloadBuffer.data(), payloadBuffer.size())};
        if (length < payloadBuffer.size())
        {
            static_cast<void>(
                publishMessage(topicView,
                               std::string_view{payloadBuffer.data(), length},
                               false,
                               payload["event"].isUnbound() ? lwmqtt_qos_t::LWMQTT_QOS0 : lwmqtt_qos_t::LWMQTT_QOS2));
        }
    }
}

/**
 * @brief Publishes a payload to a topic and tears down the connection on transport error.
 */
bool MqttExtension::publishMessage(std::string_view topic, std::string_view payload, bool retained, lwmqtt_qos_t qos)
{
    if (!connected)
    {
        return false;
    }
    lwmqtt_message_t message{
        .qos = qos,
        .retained = retained,
        .payload = const_cast<uint8_t *>(reinterpret_cast<const uint8_t *>(payload.data())),
        .payload_len = payload.size(),
    };
    if (lwmqtt_publish(&client, nullptr, makeString(topic), message, commandTimeoutMs) != lwmqtt_err_t::LWMQTT_SUCCESS)
    {
        closeConnection();
        return false;
    }
    return true;
}
