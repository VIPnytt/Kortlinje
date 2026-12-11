#pragma once

#include "constants/Kortlinje.h"
#include "constants/secrets.h"
#include "modules/ExtensionModule.h"
#include "services/WebServerService.h"

#include <array>
#include <cstdint>
#include <lwip/apps/mdns.h>
#include <lwip/netif.h>
#include <lwip/udp.h>
#include <meta>
#include <ranges>
#include <string_view>

class AlexaExtension final : public ExtensionModule
{
private:
    static constexpr std::string_view json{std::define_static_string(std::to_array<std::string_view>({
                                                                         R"({{"1":{{)",
                                                                         R"("manufacturername":"IKEA",)",
                                                                         R"("modelid":"Kortlinje",)",
                                                                         R"("name":")",
                                                                         Kortlinje::device::name,
                                                                         R"(",)",
                                                                         R"("state":{{)",
                                                                         R"("bri":{},)",
                                                                         R"("mode":"homeautomation",)",
                                                                         R"("on":{},)",
                                                                         R"("reachable":true)",
                                                                         R"(}},)",
                                                                         R"("swversion":")",
                                                                         Kortlinje::version,
                                                                         R"(",)",
                                                                         R"("type":"Dimmable light",)",
                                                                         R"("uniqueid":"00:{:012x}:00:00")",
                                                                         R"(}}}})",
                                                                     }) |
                                                                     std::views::join)};
    static constexpr std::string_view lightJson{json.substr(6U, json.size() - 8U)};
    static constexpr std::string_view upnpBasic{"HTTP/1.1 200 OK\r\n"
                                                "EXT:\r\n"
                                                "LOCATION: http://{}.{}.{}.{}:80/description.xml\r\n"
                                                "SERVER: FreeRTOS/6.0.5, UPnP/1.0, IpBridge/1.17.0\r\n"
                                                "ST: urn:schemas-upnp-org:device:basic:1\r\n"
                                                "USN: uuid:2f402f80-da50-11e1-9b23-{:012x}\r\n"
                                                "hue-bridgeid: {:06X}FFFE{:06X}\r\n"
                                                "\r\n"};
    static constexpr std::string_view upnpRoot{"HTTP/1.1 200 OK\r\n"
                                               "EXT:\r\n"
                                               "LOCATION: http://{}.{}.{}.{}:80/description.xml\r\n"
                                               "SERVER: FreeRTOS/6.0.5, UPnP/1.0, IpBridge/1.17.0\r\n"
                                               "ST: upnp:rootdevice\r\n"
                                               "USN: uuid:2f402f80-da50-11e1-9b23-{:012x}::upnp:rootdevice\r\n"
                                               "hue-bridgeid: {:06X}FFFE{:06X}\r\n"
                                               "\r\n"};
    static constexpr std::string_view xml{
        std::define_static_string(std::to_array<std::string_view>({
                                      R"(<?xml version="1.0" encoding="UTF-8"?>)",
                                      R"(<root xmlns="urn:schemas-upnp-org:device:Basic:1">)",
                                      "<device>",
                                      "<deviceType>urn:schemas-upnp-org:device:Basic:1</deviceType>",
                                      "<friendlyName>",
                                      Kortlinje::device::name,
                                      " (",
                                      Kortlinje::device::hostname,
                                      ".local)</friendlyName>",
                                      "<manufacturer>Royal Philips Electronics</manufacturer>",
                                      "<manufacturerURL>http://www.philips.com</manufacturerURL>",
                                      "<modelDescription>Philips hue Personal Wireless Lighting</modelDescription>",
                                      "<modelName>Philips hue bridge 2015</modelName>",
                                      "<modelNumber>BSB002</modelNumber>",
                                      "<modelURL>http://www.meethue.com</modelURL>",
                                      "<serialNumber>{:06X}FFFE{:06X}</serialNumber>",
                                      "<UDN>uuid:2f402f80-da50-11e1-9b23-{:012x}</UDN>",
                                      "</device>",
                                      "<specVersion>",
                                      "<major>1</major>",
                                      "<minor>0</minor>",
                                      "</specVersion>",
                                      "<URLBase>http://{}.{}.{}.{}:80/</URLBase>",
                                      "</root>",
                                  }) |
                                  std::views::join)};

    static constexpr std::array<uint8_t, 8U> steps{18U, 36U, 73U, 181U, 200U, 218U, 236U, 254U};

    static inline std::array<char, 25U> bridgeId{};

    static inline udp_pcb *upnp{nullptr};

    static void onGetDescription(WebServerService::Request &request);
    static void onGetLight(WebServerService::Request &request);
    static void onGetLights(WebServerService::Request &request);
    static void onMdnsTxt(mdns_service *service, void *txt_userdata);
    static void onPostApi(WebServerService::Request &request);
    static void onPutState(WebServerService::Request &request);
    static void onUpnp(void *arg, udp_pcb *pcb, pbuf *p, const ip_addr_t *addr, uint16_t port);

    [[nodiscard]] static uint64_t mac();

public:
    static constexpr std::string_view name{"Alexa"};

    explicit AlexaExtension() : ExtensionModule(name) {}

    void begin() override;

    static void onMdns(netif *nif);
};
