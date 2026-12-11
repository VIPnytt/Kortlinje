#pragma once

#include "modules/ModeModule.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <pico/time.h>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

class WeatherMode final : public ModeModule
{
private:
    static constexpr std::array<uint16_t, 9U> bitmapClear{
        0b000111000U,
        0b011111110U,
        0b011111110U,
        0b111111111U,
        0b111111111U,
        0b111111111U,
        0b011111110U,
        0b011111110U,
        0b000111000U,
    };
    static constexpr std::array<uint16_t, 6U> bitmapCloudy{
        0b000001110000000U,
        0b000011001111000U,
        0b001110000000110U,
        0b011000000000011U,
        0b110001000000011U,
        0b011111111111110U,
    };
    static constexpr std::array<uint16_t, 8U> bitmapCloudyPartly{
        0b000000000011100U,
        0b000000000111110U,
        0b000001110111110U,
        0b000011001111110U,
        0b001110000000111U,
        0b011000000000011U,
        0b110001000000011U,
        0b011111111111110U,
    };
    static constexpr std::array<uint16_t, 6U> bitmapFog{
        0b000000111111111U,
        0b011111111000000U,
        0b000011111111111U,
        0b111111111000000U,
        0b000001111111100U,
        0b011111111100000U,
    };
    static constexpr std::array<uint16_t, 9U> bitmapRain{
        0b000001110000000U,
        0b000011001111000U,
        0b001110000000110U,
        0b011000000000011U,
        0b110001000000011U,
        0b011111111111110U,
        0b001001001001000U,
        0b001001001001000U,
        0b001001001001000U,
    };
    static constexpr std::array<uint16_t, 9U> bitmapSnow{
        0b000001110000000U,
        0b000011001111000U,
        0b001110000000110U,
        0b011000000000011U,
        0b110001000000011U,
        0b011111111111110U,
        0b000100010001000U,
        0b010001000100010U,
        0b000100010001000U,
    };
    static constexpr std::array<uint16_t, 9U> bitmapThunder{
        0b000001110000000U,
        0b000011001111000U,
        0b001110000000110U,
        0b011000001000011U,
        0b110001010000011U,
        0b011110101111110U,
        0b000001111000000U,
        0b000000100000000U,
        0b000001000000000U,
    };
    static constexpr std::array<uint16_t, 9U> bitmapWind{
        0b1011110000000U,
        0b1010001111000U,
        0b1110000000111U,
        0b1010001111000U,
        0b1011110000000U,
        0b1000000000000U,
        0b1000000000000U,
        0b1000000000000U,
        0b1000000000000U,
    };

    static const std::array<const char *, 1U> urlsOpenMeteo;
    static const std::array<const char *, 2U> urlsWttrIn;
    static const std::array<const char *, 2U> urlsYr;

    enum class Condition : uint8_t
    {
        CLEAR,
        CLOUDY,
        CLOUDY_PARTLY,
        FOG,
        RAIN,
        SNOW,
        THUNDER,
        WIND,
    };

    struct Provider
    {
        std::string_view name;
        std::span<const char *const> urls;
        std::optional<std::pair<Condition, int16_t>> (*parse)(std::string_view body);
    };

    volatile bool tick{false};

    static const std::array<Provider, 3U> providers;

    std::span<const char *const> urls{};

    const Provider *activeProvider{nullptr};

    std::atomic<const Provider *> provider{nullptr};

    void setProvider(std::string_view providerName);

    static void draw(Condition condition, int16_t temperature);
    static void transmit(std::string_view providerName);

    [[nodiscard]] static bool onTimer(repeating_timer_t *rt);

    [[nodiscard]] static const Provider *findProvider(std::string_view providerName);

    [[nodiscard]] static std::optional<std::pair<Condition, int16_t>> parseOpenMeteo(std::string_view body);
    [[nodiscard]] static std::optional<std::pair<Condition, int16_t>> parseWttrIn(std::string_view body);
    [[nodiscard]] static std::optional<std::pair<Condition, int16_t>> parseYr(std::string_view body);

    [[nodiscard]] static std::span<const uint16_t> getSign(Condition cond);

    [[nodiscard]] static consteval std::string formatCoordinate(float value);

    template <typename T>
    [[nodiscard]] static std::optional<Condition>
    getCondition(T code, std::type_identity_t<std::span<const std::pair<Condition, std::span<const T>>>> codesets);

public:
    static constexpr std::string_view name{"Weather"};

    explicit WeatherMode() : ModeModule(name) {}

    void begin() override;
    void handle() override;
    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
    void onReceive(JsonObjectConst payload, std::string_view source) override;
};
