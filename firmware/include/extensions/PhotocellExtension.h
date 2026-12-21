#pragma once

#include "modules/ExtensionModule.h"

#include <string_view>

class PhotocellExtension final : public ExtensionModule
{
private:
    static inline volatile bool lit{false};
    static inline volatile bool pending{true};

    bool detecting{true};

    void transmit();
    static void onIrq();

public:
    static constexpr std::string_view name{"Photocell"};

    explicit PhotocellExtension() : ExtensionModule(name) {};

    void configure() override;
    void begin() override;
    void handle() override;
    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
    void onReceive(JsonObjectConst payload, std::string_view source) override;
    void setDetection(bool detect);

    [[nodiscard]] bool isDetecting() const;
    [[nodiscard]] bool isLit() const;
};
