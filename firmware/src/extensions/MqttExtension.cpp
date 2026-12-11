#include "extensions/MqttExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/board.h"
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
#include <lwip/dns.h>
#include <pico/cyw43_arch.h>
#include <pico/unique_id.h>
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
        lwmqtt_init(&client, writeBuffer.data(), writeBuffer.size(), readBuffer.data(), readBuffer.size());
        lwmqtt_set_network(&client, &net, &onNetworkRead, &onNetworkWrite);
        lwmqtt_set_timers(&client, &keepAliveTimer, &commandTimer, &onTimerSet, &onTimerGet);
        lwmqtt_set_callback(&client, nullptr, &onMessage);
    }
}

/**
 * @brief Services active MQTT traffic or drives non-blocking broker reconnection on alarm cooldown.
 */
void MqttExtension::handle()
{
    if constexpr (!Kortlinje::mqtt::host.empty())
    {
        if (connected)
        {
            size_t available{0U};
            bool alive{false};
            cyw43_arch_lwip_begin();
            alive = net.pcb != nullptr && !net.peerClosed && net.state == Socket::State::Connected;
            if (net.rxHead != nullptr)
            {
                available = static_cast<size_t>(net.rxHead->tot_len - net.rxOffset);
            }
            cyw43_arch_lwip_end();
            if (!alive && available == 0U)
            {
                closeConnection();
                return;
            }
            if (available > 0U)
            {
                if (lwmqtt_yield(&client, available, commandTimeoutMs) != lwmqtt_err_t::LWMQTT_SUCCESS)
                {
                    closeConnection();
                    return;
                }
            }
            if (lwmqtt_keep_alive(&client, commandTimeoutMs) != lwmqtt_err_t::LWMQTT_SUCCESS)
            {
                closeConnection();
            }
            return;
        }
        cyw43_arch_lwip_begin();
        const Socket::State state{net.state};
        cyw43_arch_lwip_end();
        if (state == Socket::State::Connected)
        {
            lwmqtt_connect_options_t options{};
            options.keep_alive = 0b1U << 6U;
            options.clean_session = false;
            options.client_id = makeString(Kortlinje::device::hostname);
            if constexpr (!Kortlinje::mqtt::password.empty())
            {
                options.password = makeString(Kortlinje::mqtt::password);
            }
            if constexpr (!Kortlinje::mqtt::username.empty())
            {
                options.username = makeString(Kortlinje::mqtt::username);
            }
            lwmqtt_will_t will{};
            will.topic = makeString(availabilityTopic);
            will.qos = lwmqtt_qos_t::LWMQTT_QOS1;
            will.retained = true;
            if (lwmqtt_connect(&client, &options, &will, commandTimeoutMs) != lwmqtt_err_t::LWMQTT_SUCCESS)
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
        else if (state == Socket::State::Failed)
        {
            closeConnection();
        }
        else if (state == Socket::State::Resolving || state == Socket::State::Connecting)
        {
            if (time_reached(connectDeadline))
            {
                closeConnection();
            }
        }
        else if (tick && ConnectivityService::isConnected())
        {
            tick = false;
            connectDeadline = make_timeout_time_us(0b1ULL << 22U);
            add_alarm_in_us(0b1ULL << 26U, &onAlarm, this, true);
            cyw43_arch_lwip_begin();
            net.state = Socket::State::Resolving;
            const err_t dnsErr{dns_gethostbyname(Kortlinje::mqtt::host.data(), &net.remoteIp, &onDnsFound, nullptr)};
            if (dnsErr == err_enum_t::ERR_OK)
            {
                startTcpConnect();
            }
            else if (dnsErr != err_enum_t::ERR_INPROGRESS)
            {
                net.state = Socket::State::Failed;
            }
            cyw43_arch_lwip_end();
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
        }
        closeConnection();
    }
}

/**
 * @brief Reports whether the MQTT session is currently connected.
 *
 * @return True if connected to the broker, false otherwise.
 */
bool MqttExtension::isConnected() { return connected; }

/**
 * @brief Marks the MQTT session disconnected and tears down the underlying lwIP TCP PCB.
 */
void MqttExtension::closeConnection()
{
    connected = false;
    connectDeadline = nil_time;
    cyw43_arch_lwip_begin();
    if (net.pcb != nullptr)
    {
        tcp_pcb *const pcb{net.pcb};
        net.pcb = nullptr;
        tcp_arg(pcb, nullptr);
        tcp_recv(pcb, nullptr);
        tcp_err(pcb, nullptr);
        if (tcp_close(pcb) != err_enum_t::ERR_OK)
        {
            tcp_abort(pcb);
        }
    }
    if (net.rxHead != nullptr)
    {
        pbuf_free(net.rxHead);
        net.rxHead = nullptr;
    }
    net.rxOffset = 0U;
    net.peerClosed = false;
    net.state = Socket::State::Closed;
    cyw43_arch_lwip_end();
}

/**
 * @brief Builds and publishes the device's Home Assistant MQTT discovery configuration.
 */
void MqttExtension::discover()
{
    std::array<char, (2U * PICO_UNIQUE_BOARD_ID_SIZE_BYTES) + 1U> chipId{};
    pico_get_unique_board_id_string(chipId.data(), chipId.size());
    std::array<uint8_t, 6U> mac{};
    const std::string unique{std::format("0x{}_", chipId.data())};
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
    cyw43_arch_lwip_begin();
    static_cast<void>(cyw43_wifi_get_mac(&cyw43_state, CYW43_ITF_STA, mac.data()));
    cyw43_arch_lwip_end();
    device[HomeAssistant::Abbreviations::Device::connections][1U][0U].set("mac");
    device[HomeAssistant::Abbreviations::Device::connections][1U][1U].set(formatMac(mac));
    device[HomeAssistant::Abbreviations::Device::hw_version].set(Kortlinje::board::type);
    device[HomeAssistant::Abbreviations::Device::identifiers][0U].set(std::format("0x{}", chipId.data()));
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
    discovered = publishMessage(std::format("homeassistant/device/0x{}/config", chipId.data()),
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
 * @brief lwIP DNS completion callback that initiates the TCP connection on resolution success.
 */
void MqttExtension::onDnsFound(const char *hostname, const ip_addr_t *ipaddr, void *arg)
{
    static_cast<void>(hostname);
    static_cast<void>(arg);
    if (net.state != Socket::State::Resolving)
    {
        return;
    }
    if (ipaddr == nullptr)
    {
        net.state = Socket::State::Failed;
        return;
    }
    net.remoteIp = *ipaddr;
    startTcpConnect();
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
 * @brief LWMQTT transport callback that reads available bytes from the lwIP pbuf queue up to a timeout.
 */
lwmqtt_err_t MqttExtension::onNetworkRead(void *reference, uint8_t *buffer, size_t length, size_t *readBytes,
                                          uint32_t timeoutMs)
{
    static_cast<void>(reference);
    const absolute_time_t deadline{make_timeout_time_us(static_cast<uint64_t>(timeoutMs) * 1'000ULL)};
    for (;;)
    {
        cyw43_arch_lwip_begin();
        if (net.rxHead != nullptr)
        {
            size_t copied{0U};
            while (net.rxHead != nullptr && copied < length)
            {
                const size_t chunk{std::min<size_t>(length - copied, net.rxHead->len - net.rxOffset)};
                std::memcpy(buffer + copied, static_cast<const uint8_t *>(net.rxHead->payload) + net.rxOffset, chunk);
                copied += chunk;
                net.rxOffset += static_cast<uint16_t>(chunk);
                if (net.rxOffset >= net.rxHead->len)
                {
                    pbuf *const next{net.rxHead->next};
                    if (next != nullptr)
                    {
                        pbuf_ref(next);
                    }
                    pbuf_free(net.rxHead);
                    net.rxHead = next;
                    net.rxOffset = 0U;
                }
            }
            if (copied > 0U && net.pcb != nullptr)
            {
                tcp_recved(net.pcb, static_cast<uint16_t>(copied));
            }
            cyw43_arch_lwip_end();
            *readBytes = copied;
            return lwmqtt_err_t::LWMQTT_SUCCESS;
        }
        const bool dead{net.pcb == nullptr || net.peerClosed || net.state != Socket::State::Connected};
        cyw43_arch_lwip_end();
        if (dead)
        {
            return lwmqtt_err_t::LWMQTT_NETWORK_FAILED_READ;
        }
        if (time_reached(deadline))
        {
            *readBytes = 0U;
            return lwmqtt_err_t::LWMQTT_SUCCESS;
        }
        sleep_us(0b1ULL << 10U);
    }
}

/**
 * @brief LWMQTT transport callback that writes bytes to the lwIP TCP PCB in MSS-bounded chunks.
 */
lwmqtt_err_t MqttExtension::onNetworkWrite(void *reference, uint8_t *buffer, size_t length, size_t *writtenBytes,
                                           uint32_t timeoutMs)
{
    static_cast<void>(reference);
    absolute_time_t deadline{make_timeout_time_us(static_cast<uint64_t>(timeoutMs) * 1'000ULL)};
    size_t sent{0U};
    while (sent < length)
    {
        bool queued{false};
        bool failed{false};
        cyw43_arch_lwip_begin();
        if (net.pcb == nullptr || net.peerClosed || net.state != Socket::State::Connected)
        {
            failed = true;
        }
        else
        {
            while (sent < length)
            {
                const uint16_t sndbuf{tcp_sndbuf(net.pcb)};
                if (sndbuf == 0U)
                {
                    break;
                }
                const uint16_t chunk{
                    static_cast<uint16_t>(std::min<size_t>({length - sent, sndbuf, static_cast<size_t>(TCP_MSS)}))};
                const err_t err{tcp_write(net.pcb, buffer + sent, chunk, TCP_WRITE_FLAG_COPY)};
                if (err == err_enum_t::ERR_OK)
                {
                    sent += chunk;
                    queued = true;
                }
                else if (err == err_enum_t::ERR_MEM)
                {
                    break;
                }
                else
                {
                    failed = true;
                    break;
                }
            }
            if (queued && !failed)
            {
                static_cast<void>(tcp_output(net.pcb));
            }
        }
        cyw43_arch_lwip_end();
        if (failed)
        {
            return lwmqtt_err_t::LWMQTT_NETWORK_FAILED_WRITE;
        }
        if (sent >= length)
        {
            break;
        }
        if (queued)
        {
            deadline = make_timeout_time_us(static_cast<uint64_t>(timeoutMs) * 1'000ULL);
        }
        else if (time_reached(deadline))
        {
            return lwmqtt_err_t::LWMQTT_NETWORK_FAILED_WRITE;
        }
        sleep_us(0b1ULL << 10U);
    }
    *writtenBytes = sent;
    return lwmqtt_err_t::LWMQTT_SUCCESS;
}

/**
 * @brief lwIP TCP connect completion callback.
 */
err_t MqttExtension::onTcpConnected(void *arg, tcp_pcb *tpcb, err_t err)
{
    static_cast<void>(arg);
    if (err != err_enum_t::ERR_OK || tpcb != net.pcb)
    {
        net.state = Socket::State::Failed;
        return err_enum_t::ERR_OK;
    }
    tcp_nagle_disable(tpcb);
    net.state = Socket::State::Connected;
    return err_enum_t::ERR_OK;
}

/**
 * @brief lwIP TCP error callback (PCB is already freed by lwIP prior to entry).
 */
void MqttExtension::onTcpErr(void *arg, err_t err)
{
    static_cast<void>(arg);
    static_cast<void>(err);
    net.pcb = nullptr;
    net.peerClosed = true;
    net.state = Socket::State::Failed;
}

/**
 * @brief lwIP TCP receive callback that queues incoming pbufs for Core 0 consumption.
 */
err_t MqttExtension::onTcpRecv(void *arg, tcp_pcb *tpcb, pbuf *p, err_t err)
{
    static_cast<void>(arg);
    if (p == nullptr)
    {
        net.peerClosed = true;
        return err_enum_t::ERR_OK;
    }
    if (err != err_enum_t::ERR_OK || tpcb != net.pcb)
    {
        pbuf_free(p);
        return err_enum_t::ERR_OK;
    }
    if (net.rxHead == nullptr)
    {
        net.rxHead = p;
    }
    else
    {
        pbuf_cat(net.rxHead, p);
    }
    return err_enum_t::ERR_OK;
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

/**
 * @brief Allocates an lwIP TCP PCB and initiates a non-blocking connect to net.remoteIp (caller holds lwIP lock).
 */
void MqttExtension::startTcpConnect()
{
    tcp_pcb *const pcb{tcp_new_ip_type(lwip_ip_addr_type::IPADDR_TYPE_V4)};
    if (pcb == nullptr)
    {
        net.state = Socket::State::Failed;
        return;
    }
    net.pcb = pcb;
    net.state = Socket::State::Connecting;
    tcp_arg(pcb, &net);
    tcp_recv(pcb, &onTcpRecv);
    tcp_err(pcb, &onTcpErr);
    if (tcp_connect(pcb, &net.remoteIp, 1'883U, &onTcpConnected) != err_enum_t::ERR_OK)
    {
        net.pcb = nullptr;
        tcp_arg(pcb, nullptr);
        tcp_recv(pcb, nullptr);
        tcp_err(pcb, nullptr);
        tcp_abort(pcb);
        net.state = Socket::State::Failed;
    }
}
