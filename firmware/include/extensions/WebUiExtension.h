#pragma once

#include "modules/ExtensionModule.h"
#include "services/WebServerService.h"

#include <array>
#include <pico/time.h>
#include <span>
#include <string_view>

class WebUiExtension final : public ExtensionModule
{
private:
    volatile bool pending{true};

    static inline uint64_t interval{0b1ULL << 16U};

    static void onGetCss();
    static void onGetJavascript();
    static void onGetSvg();
    static void onHtml();
    static void serveAsset(std::span<const char> content, const char *mimeType, const std::array<char, 11U> &etag,
                           bool corsHead = false);

    [[nodiscard]] static int64_t onAlarm(alarm_id_t id, void *user_data);

public:
    static constexpr std::string_view name{"Web UI"};

    explicit WebUiExtension() : ExtensionModule(name) {};

    static inline bool render{false};

    void begin() override;
    void handle() override;
};
