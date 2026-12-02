#pragma once

#include "constants/secrets.h"
#include "modules/ServiceModule.h"

#include <array>
#include <atomic>
#include <bit>
#include <span>
#include <string>

namespace Display::grid
{
inline constexpr uint8_t columns{42U};
inline constexpr uint8_t rows{9U};
inline constexpr uint8_t maxX{columns - 1U};
inline constexpr uint8_t maxY{rows - 1U};
inline constexpr uint16_t pixels{columns * rows};
inline constexpr uint8_t bytes{(pixels + 7U) >> 3U};
} // namespace Display::grid

class DisplayService final : public ServiceModule
{
public:
    static constexpr std::string_view name{"Display"};

    explicit DisplayService() : ServiceModule(name) {};

    enum class Brightness : uint8_t
    {
        DUTY1,
        DUTY2,
        DUTY4,
        DUTY10,
        DUTY11,
        DUTY12,
        DUTY13,
        DUTY14,
    };

    enum class Symbol : uint8_t
    {
        AM,
        PM,
        ALARM1,
        SNOOZE,
        ALARM2,
        STATUS,
    };

    void begin();
    void handle();
    void flush();
    void transmit();

    static void drawCircleOutline(float x, float y, float radius, bool lit);
    static void drawCircleSolid(float x, float y, float radius, bool lit);
    static void drawLineHorizontal(uint8_t xMin, size_t columns, uint8_t y, bool lit);
    static void drawLineVertical(uint8_t x, uint8_t yMin, uint8_t yMax, bool lit);
    static void drawRectangleOutline(size_t minX, size_t columns, size_t minY, size_t maxY, bool lit);
    static void drawRectangleSolid(uint8_t minX, uint8_t columns, uint8_t minY, uint8_t maxY, bool lit);
    static void fillColumn(uint8_t x, bool lit);
    static void fillColumns(uint8_t minX, uint8_t columns, bool lit);
    static void fillFrame(bool lit);
    static void fillRow(uint8_t y, bool lit);
    static void fillRows(size_t minY, size_t rows, bool lit);
    static void invertFrame();
    static void onHomeAssistant(JsonDocument &discovery, std::string_view unique);
    static void onReceive(JsonObjectConst payload, std::string_view source);
    static void applyBrightness(Brightness _brightness);
    static void restoreBrightness();
    static void setBrightness(Brightness _brightness);
    static void setFrame(std::span<const uint8_t, Display::grid::bytes> _frame);
    static void setPixel(uint8_t x, uint8_t y, bool lit);
    static void setPixel(size_t idx, bool lit);
    static void setPixel(Symbol symbol, bool lit);
    static void setPower(bool enable);

    [[nodiscard]] static bool getPixel(size_t idx);
    [[nodiscard]] static bool getPixel(uint8_t x, uint8_t y);
    [[nodiscard]] static bool getPixel(Symbol symbol);
    [[nodiscard]] static bool getPower();

    [[nodiscard]] static std::array<uint8_t, Display::grid::bytes> getFrame();

    [[nodiscard]] static Brightness getBrightness();

    [[nodiscard]] static uint32_t getManualRevision();

    [[nodiscard]] static bool isInitialized();

private:
    static constexpr size_t leds{(Display::grid::pixels + 0x7FU) & ~0x7FU};
    static constexpr size_t chips{leds >> 7U};
    static constexpr size_t words{leds >> 5U};

    static constexpr uint32_t gridTailMask{(0b1U << (Display::grid::pixels & 31U)) - 1U};

    static_assert(std::endian::native == std::endian::little);
    static_assert(words * sizeof(uint32_t) == Display::grid::bytes);
    static_assert((Display::grid::pixels & 31U) != 0U);

    static inline bool pending{false};
    static inline bool power{false};
    static inline bool render{false};

    static inline std::array<uint32_t, words> frame{};

    static inline std::array<size_t, chips> txBank{};

    std::array<uint, chips> sclk{
        Kortlinje::pin::display_sclk1,
        Kortlinje::pin::display_sclk2,
        Kortlinje::pin::display_sclk3,
    };
    std::array<uint, chips> sda{
        Kortlinje::pin::display_sda1,
        Kortlinje::pin::display_sda2,
        Kortlinje::pin::display_sda3,
    };

    alignas(4U) std::array<std::array<uint8_t, 16U>, chips> vkBuffer{};

    alignas(4U) static inline std::array<std::array<std::array<uint16_t, 18U>, 2U>, chips> txBuffer{};

    static inline Brightness brightness{Brightness::DUTY14};
    static inline Brightness manualBrightness{Brightness::DUTY14};

    static inline std::atomic<bool> initialized{false};

    static inline std::atomic<uint32_t> manualRevision{0UL};

    static void fillBits(size_t offset, size_t count, bool lit);
    static void sendBrightness();
    static void setBit(size_t idx, bool lit);
};
