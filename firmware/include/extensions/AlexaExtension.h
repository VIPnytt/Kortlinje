#pragma once

#include "modules/ExtensionModule.h"

#include <AsyncUDP.h>
#include <array>
#include <cstdint>
#include <string_view>

class AlexaExtension final : public ExtensionModule
{
private:
    static inline AsyncUDP upnp{};

    static void onGetDescription();
    static void onGetLight();
    static void onGetLights();
    static void onPostApi();
    static void onPutState();
    static void onUpnp(AsyncUDPPacket &packet);

    [[nodiscard]] static uint64_t mac();

    [[nodiscard]] static std::array<char, 0b1U << 8U> light();

public:
    static constexpr std::string_view name{"Alexa"};

    explicit AlexaExtension() : ExtensionModule(name) {};

    void begin() override;

    static void onMdns();
};
