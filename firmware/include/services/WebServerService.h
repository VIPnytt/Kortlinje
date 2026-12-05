#pragma once

#include "handlers/WebSocketHandler.h"
#include "modules/ServiceModule.h"

#include <WebServer.h>
#include <array>
#include <span>
#include <string_view>

class WebServerService final : public ServiceModule
{
public:
    static constexpr std::string_view name{"Web server"};

    static constexpr std::array<char, 11U> etag(std::span<const char> data)
    {
        uint32_t hash{2'166'136'261UL};
        for (const char byte : data)
        {
            hash ^= static_cast<uint8_t>(byte);
            hash *= 16'777'619UL;
        }
        std::array<char, 11U> out{{'"', '0', '0', '0', '0', '0', '0', '0', '0', '"', '\0'}};
        for (size_t idx{1U}; idx < 9U; ++idx)
        {
            const uint8_t nibble{static_cast<uint8_t>((hash >> ((8U - idx) * 4U)) & 0xFU)};
            out[idx] = static_cast<char>(nibble < 10U ? ('0' + nibble) : ('A' + (nibble - 10U)));
        }
        return out;
    }

    explicit WebServerService() : ServiceModule(name) {}

    static inline WebServer http{80U};

    static inline WebSocketHandler socket{81U};

    void begin();
    void handle();

private:
    static void onGetCss();
    static void onGetJavascript();
    static void onGetSvg();
    static void onHtml();
    static void onGetRest();
    static void onNotFound();
    static void onPatchRest();
    static void serveAsset(std::span<const char> content, const char *mimeType, const std::array<char, 11U> &etag,
                           bool corsHead = false);
};
