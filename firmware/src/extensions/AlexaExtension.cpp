#include "extensions/AlexaExtension.h"

#include "constants/Kortlinje.h"
#include "services/DisplayService.h"
#include "services/WebServerService.h"

#include <WiFi.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <lwip/igmp.h>
#include <string_view>

/**
 * @brief Initializes the Alexa-compatible HTTP and UPnP services.
 */
void AlexaExtension::begin()
{
    WebServerService::on(WebServerService::Method::Post, "/api", &onPostApi);
    WebServerService::on(WebServerService::Method::Get, "/api/alexa/lights", &onGetLights);
    WebServerService::on(WebServerService::Method::Get, "/api/alexa/lights/1", &onGetLight);
    WebServerService::on(WebServerService::Method::Put, "/api/alexa/lights/1/state", &onPutState);
    WebServerService::on(WebServerService::Method::Get, "/description.xml", &onGetDescription);
}

uint64_t AlexaExtension::mac()
{
    static uint64_t cached{0U};
    if (cached == 0U)
    {
        std::array<uint8_t, 6U> raw{};
        WiFi.macAddress(raw.data());
        cached = (static_cast<uint64_t>(raw[0U]) << 40U) | (static_cast<uint64_t>(raw[1U]) << 32U) |
                 (static_cast<uint64_t>(raw[2U]) << 24U) | (static_cast<uint64_t>(raw[3U]) << 16U) |
                 (static_cast<uint64_t>(raw[4U]) << 8U) | static_cast<uint64_t>(raw[5U]);
    }
    return cached;
}

void AlexaExtension::onGetDescription(WebServerService::Request &request)
{
    const uint64_t _mac{mac()};
    const IPAddress ip{WiFi.localIP()};
    std::array<char, xml.size() + 9U> response{};
    const auto [end, _]{std::format_to_n(
        response.begin(), response.size(), xml, _mac >> 24U, _mac & 0xFFFFFFU, _mac, ip[0U], ip[1U], ip[2U], ip[3U])};
    request.send(WebServerService::Status::Ok,
                 "text/xml",
                 std::string_view{response.data(), static_cast<size_t>(end - response.begin())});
}

void AlexaExtension::onGetLight(WebServerService::Request &request)
{
    std::array<char, lightJson.size() + 5U> response{};
    const auto [end, _]{std::format_to_n(response.begin(),
                                         response.size(),
                                         lightJson,
                                         steps[static_cast<size_t>(DisplayService::getBrightness())],
                                         DisplayService::getPower(),
                                         mac())};
    request.send(WebServerService::Status::Ok,
                 "application/json",
                 std::string_view{response.data(), static_cast<size_t>(end - response.begin())});
}

void AlexaExtension::onGetLights(WebServerService::Request &request)
{
    std::array<char, json.size() + 3U> response{};
    const auto [end, _]{std::format_to_n(response.begin(),
                                         response.size(),
                                         json,
                                         steps[static_cast<size_t>(DisplayService::getBrightness())],
                                         DisplayService::getPower(),
                                         mac())};
    request.send(WebServerService::Status::Ok,
                 "application/json",
                 std::string_view{response.data(), static_cast<size_t>(end - response.begin())});
}

/**
 * @brief Advertises the Hue-compatible mDNS service and bridge metadata.
 */
void AlexaExtension::onMdns(netif *nif)
{
    static constexpr ip_addr_t addr IPADDR4_INIT_BYTES(239U, 255U, 255U, 250U);
    if (upnp != nullptr)
    {
        udp_recv(upnp, nullptr, nullptr);
        udp_remove(upnp);
        upnp = nullptr;
        igmp_leavegroup(IP4_ADDR_ANY4, ip_2_ip4(&addr));
    }
    if (igmp_joingroup(IP4_ADDR_ANY4, ip_2_ip4(&addr)) == err_enum_t::ERR_OK)
    {
        upnp = udp_new_ip_type(lwip_ip_addr_type::IPADDR_TYPE_V4);
        if (upnp != nullptr && udp_bind(upnp, IP_ADDR_ANY, 1'900U) == err_enum_t::ERR_OK)
        {
            udp_recv(upnp, &onUpnp, nullptr);
        }
        else
        {
            if (upnp != nullptr)
            {
                udp_remove(upnp);
                upnp = nullptr;
            }
            igmp_leavegroup(IP4_ADDR_ANY4, ip_2_ip4(&addr));
        }
    }
    const uint64_t _mac{mac()};
    std::format_to_n(bridgeId.begin(), bridgeId.size(), "bridgeid={:06X}FFFE{:06X}", _mac >> 24U, _mac & 0xFFFFFFU);
    mdns_resp_add_service(
        nif, Kortlinje::device::hostname.data(), "_hue", mdns_sd_proto::DNSSD_PROTO_TCP, 80U, &onMdnsTxt, nullptr);
}

void AlexaExtension::onMdnsTxt(mdns_service *service, void *txt_userdata)
{
    static_cast<void>(txt_userdata);
    static constexpr std::string_view modelId{"modelid=BSB002"};
    mdns_resp_add_service_txtitem(service, bridgeId.data(), static_cast<u8_t>(bridgeId.size()));
    mdns_resp_add_service_txtitem(service, modelId.data(), static_cast<u8_t>(modelId.size()));
}

/**
 * @brief Applies brightness and power updates from a JSON request body.
 */
void AlexaExtension::onPutState(WebServerService::Request &request)
{
    const std::string_view body{request.body()};
    JsonDocument doc{};
    if (deserializeJson(doc, body.data(), body.size()) == DeserializationError::Code::Ok)
    {
        if (const JsonVariantConst bri{doc["bri"]}; bri.is<uint8_t>())
        {
            const uint8_t value{bri.as<uint8_t>()};
            const auto it{std::ranges::min_element(
                steps, {}, [value](uint8_t step) { return step > value ? step - value : value - step; })};
            const auto brightness{static_cast<DisplayService::Brightness>(it - steps.begin())};
            if (DisplayService::getBrightness() != brightness)
            {
                DisplayService::setBrightness(brightness);
            }
        }
        if (const JsonVariantConst power{doc["on"]}; power.is<bool>())
        {
            DisplayService::setPower(power.as<bool>());
        }
    }
    const std::string_view reply{DisplayService::getPower() ? R"([{"success":{"/lights/1/state/on":true}}])"
                                                            : R"([{"success":{"/lights/1/state/on":false}}])"};
    request.send(WebServerService::Status::Ok, "application/json", reply);
}

/**
 * @brief Handles API authentication requests with a successful Alexa user response.
 */
void AlexaExtension::onPostApi(WebServerService::Request &request)
{
    static constexpr std::string_view reply{R"([{"success":{"username":"alexa"}}])"};
    request.send(WebServerService::Status::Ok, "application/json", reply);
}

/**
 * @brief Responds to Hue-compatible UPnP discovery requests.
 */
void AlexaExtension::onUpnp(void *arg, udp_pcb *pcb, pbuf *p, const ip_addr_t *addr, uint16_t port)
{
    static_cast<void>(arg);
    if (p == nullptr)
    {
        return;
    }
    static constexpr std::string_view mSearch{"M-SEARCH"};
    if (pbuf_memcmp(p, 0U, mSearch.data(), static_cast<uint16_t>(mSearch.size())) == 0U)
    {
        static constexpr std::string_view rootDevice{"upnp:rootdevice"};
        const bool root{pbuf_memfind(p,
                                     rootDevice.data(),
                                     static_cast<uint16_t>(rootDevice.size()),
                                     static_cast<uint16_t>(mSearch.size())) != 0xFFFFU};
        const auto capacity{static_cast<uint16_t>((root ? upnpRoot.size() : upnpBasic.size()) + 9U)};
        if (pbuf * reply{pbuf_alloc(pbuf_layer::PBUF_TRANSPORT, capacity, pbuf_type::PBUF_RAM)})
        {
            const uint64_t _mac{mac()};
            const IPAddress ip{WiFi.localIP()};
            auto *const payload{static_cast<char *>(reply->payload)};
            const char *end{payload};
            if (root)
            {
                end = std::format_to_n(payload,
                                       capacity,
                                       upnpRoot,
                                       ip[0U],
                                       ip[1U],
                                       ip[2U],
                                       ip[3U],
                                       _mac,
                                       _mac >> 24U,
                                       _mac & 0xFFFFFFU)
                          .out;
            }
            else
            {
                end = std::format_to_n(payload,
                                       capacity,
                                       upnpBasic,
                                       ip[0U],
                                       ip[1U],
                                       ip[2U],
                                       ip[3U],
                                       _mac,
                                       _mac >> 24U,
                                       _mac & 0xFFFFFFU)
                          .out;
            }
            pbuf_realloc(reply, static_cast<uint16_t>(end - payload));
            udp_sendto(pcb, reply, addr, port);
            pbuf_free(reply);
        }
    }
    pbuf_free(p);
}
