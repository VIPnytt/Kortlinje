#pragma once

#include "modules/ExtensionModule.h"
#include "services/WebServerService.h"

#include <string_view>

class OtaExtension final : public ExtensionModule
{
private:
    static void onPost(WebServerService::Request &request);
    static void onStart();
    static void transmit();

public:
    static constexpr std::string_view name{"OTA"};

    explicit OtaExtension() : ExtensionModule(name) {}

    void begin() override;
};
