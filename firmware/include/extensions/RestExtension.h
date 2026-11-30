#pragma once

#include "modules/ExtensionModule.h"

#include <string_view>

class RestExtension final : public ExtensionModule
{
private:
    static void onGet();
    static void onPatch();

public:
    static constexpr std::string_view name{"Rest"};

    explicit RestExtension() : ExtensionModule(name) {};

    void begin() override;
};
