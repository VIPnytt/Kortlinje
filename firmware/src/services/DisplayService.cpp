#include "services/DisplayService.h"

#include "constants/HomeAssistant.h"
#include "extensions/MirrorExtension.h"
#include "extensions/MqttExtension.h"
#include "extensions/WebUiExtension.h"
#include "fonts/KortlinjeFont.h"
#include "handlers/ConfigHandler.h"
#include "handlers/TextHandler.h"
#include "pio/display.pio.h"
#include "services/DeviceService.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <meta>
#include <string>

void DisplayService::begin()
{
#ifdef PIN_LED
    pinMode(PIN_LED, PinMode::OUTPUT_2MA);
#endif // PIN_LED
    pio_add_program_at_offset(pio0, &display_program, 0U);
    for (size_t chip{0U}; chip < chips; ++chip)
    {
        pio_sm_claim(pio0, chip);
        dma_channel_claim(chip);
        pio_sm_config pio{display_program_get_default_config(0U)};
        sm_config_set_sideset_pins(&pio, sclk[chip]);
        sm_config_set_out_pins(&pio, sda[chip], 1U);
        sm_config_set_set_pins(&pio, sda[chip], 1U);
        sm_config_set_out_shift(&pio, true, true, 9U);
        sm_config_set_fifo_join(&pio, pio_fifo_join::PIO_FIFO_JOIN_TX);
        sm_config_set_clkdiv_int_frac8(&pio, static_cast<uint32_t>(F_CPU) / 4'000'000UL, 0U);
        pio_gpio_init(pio0, sclk[chip]);
        pio_gpio_init(pio0, sda[chip]);
        gpio_set_drive_strength(sclk[chip], gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
        gpio_set_drive_strength(sda[chip], gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
        pio_sm_set_consecutive_pindirs(pio0, chip, sclk[chip], 1U, true);
        pio_sm_set_consecutive_pindirs(pio0, chip, sda[chip], 1U, true);
        const uint32_t mask{(0b1U << sda[chip]) | (0b1U << sclk[chip])};
        pio_sm_set_pins_with_mask(pio0, chip, mask, mask);
        pio_sm_init(pio0, chip, display_offset_idle, &pio);
        pio_sm_set_enabled(pio0, chip, true);
        dma_channel_config_t dma{dma_channel_get_default_config(chip)};
        channel_config_set_transfer_data_size(&dma, dma_channel_transfer_size::DMA_SIZE_16);
        channel_config_set_read_increment(&dma, true);
        channel_config_set_write_increment(&dma, false);
        channel_config_set_dreq(&dma, pio_get_dreq(pio0, chip, true));
        txBuffer[chip][1U][0U] = static_cast<uint16_t>(0xC0U << 1U);
        txBuffer[chip][1U][17U] = 1U;
        dma_channel_configure(chip, &dma, &pio0->txf[chip], txBuffer[chip][1U].data(), txBuffer[chip][1U].size(), true);
    }
    ConfigHandler::get(name, "brightness", brightness);
    manualBrightness = brightness;
    const KortlinjeFont font{};
    TextHandler("Hej! ♥", font).draw();
    setPower(true);
    flush();
    // begin() runs on core 1; automatic brightness on core 0 must wait for this.
    initialized.store(true, std::memory_order_release);
}

void DisplayService::handle()
{
    if (pending)
    {
        transmit();
        pending = false;
    }
}

void DisplayService::drawCircleOutline(float x, float y, float radius, bool lit)
{
    const float radiusSq{radius * radius};
    for (size_t _x{static_cast<size_t>(max(.0F, ceilf(x - radius)))};
         _x <= min(Display::grid::maxX, static_cast<unsigned int>(floorf(x + radius)));
         ++_x)
    {
        const float xDistance{static_cast<float>(_x) - x};
        const float yDistance{sqrtf(max(.0F, radiusSq - (xDistance * xDistance)))};
        const int top{static_cast<int>(ceilf(y - yDistance))};
        for (int _y{max(0, top - 1)}; _y <= min(static_cast<int>(Display::grid::maxY), top + 1); ++_y)
        {
            const float _yDistance{static_cast<float>(_y) - y};
            if (fabsf((xDistance * xDistance) + (_yDistance * _yDistance) - radiusSq) < radius)
            {
                setBit(_x + (static_cast<size_t>(_y) * Display::grid::columns), lit);
            }
        }
        const int bottom{static_cast<int>(floorf(y + yDistance))};
        for (int _y{max(0, bottom - 1)}; _y <= min(static_cast<int>(Display::grid::maxY), bottom + 1); ++_y)
        {
            const float _dy{static_cast<float>(_y) - y};
            if (fabsf((xDistance * xDistance) + (_dy * _dy) - radiusSq) < radius)
            {
                setBit(_x + (static_cast<size_t>(_y) * Display::grid::columns), lit);
            }
        }
    }
    for (size_t _y{static_cast<size_t>(max(.0F, ceilf(y - radius)))};
         _y <= min(Display::grid::maxY, static_cast<unsigned int>(floorf(y + radius)));
         ++_y)
    {
        const float yDistance{static_cast<float>(_y) - y};
        const float xDistance{sqrtf(max(.0F, radiusSq - (yDistance * yDistance)))};
        const int left{static_cast<int>(ceilf(x - xDistance))};
        for (int _x{max(0, left - 1)}; _x <= min(static_cast<int>(Display::grid::maxX), left + 1); ++_x)
        {
            const float _xDistance{static_cast<float>(_x) - x};
            if (fabsf((_xDistance * _xDistance) + (yDistance * yDistance) - radiusSq) < radius)
            {
                setBit(static_cast<size_t>(_x) + (_y * Display::grid::columns), lit);
            }
        }
        const int right{static_cast<int>(floorf(x + xDistance))};
        for (int _x{max(0, right - 1)}; _x <= min(static_cast<int>(Display::grid::maxX), right + 1); ++_x)
        {
            const float _xDistance{static_cast<float>(_x) - x};
            if (fabsf((_xDistance * _xDistance) + (yDistance * yDistance) - radiusSq) < radius)
            {
                setBit(static_cast<size_t>(_x) + (_y * Display::grid::columns), lit);
            }
        }
    }
    render = true;
}

void DisplayService::drawCircleSolid(float x, float y, float radius, bool lit)
{
    const float radiusSq{radius * radius};
    for (size_t _y{static_cast<size_t>(max(.0F, ceilf(y - radius)))};
         _y <= min(Display::grid::maxY, static_cast<unsigned int>(floorf(y + radius)));
         ++_y)
    {
        const float yDistance{static_cast<float>(_y) - y};
        const float xDistance{sqrtf(max(.0F, radiusSq - (yDistance * yDistance)))};
        const size_t minX{static_cast<size_t>(max(.0F, ceilf(x - xDistance)))};
        fillBits(minX + (_y * Display::grid::columns),
                 min<size_t>(Display::grid::maxX, static_cast<size_t>(floorf(x + xDistance))) - minX + 1U,
                 lit);
    }
    render = true;
}

void DisplayService::drawLineHorizontal(uint8_t xMin, size_t columns, uint8_t y, bool lit)
{
    fillBits(xMin + (y * Display::grid::columns), columns, lit);
    render = true;
}

void DisplayService::drawLineVertical(uint8_t x, uint8_t yMin, uint8_t yMax, bool lit)
{
    for (size_t idx{static_cast<size_t>(x + (yMin * Display::grid::columns))};
         idx <= x + (yMax * Display::grid::columns);
         idx += Display::grid::columns)
    {
        setBit(idx, lit);
    }
    render = true;
}

void DisplayService::drawRectangleOutline(size_t minX, size_t columns, size_t minY, size_t maxY, bool lit)
{
    fillBits(minX + (minY * Display::grid::columns), columns, lit);
    fillBits(minX + (maxY * Display::grid::columns), columns, lit);
    const size_t maxX{static_cast<size_t>(minX + columns - 1U)};
    for (size_t y{static_cast<size_t>(minY + 1U)}; y < maxY; ++y)
    {
        setBit(minX + (y * Display::grid::columns), lit);
        setBit(maxX + (y * Display::grid::columns), lit);
    }
    render = true;
}

void DisplayService::drawRectangleSolid(uint8_t minX, uint8_t columns, uint8_t minY, uint8_t maxY, bool lit)
{
    for (size_t y{minY}; y <= maxY; ++y)
    {
        fillBits(minX + (y * Display::grid::columns), columns, lit);
    }
    render = true;
}

void DisplayService::fillBits(size_t offset, size_t count, bool lit)
{
    size_t word{offset >> 5U};
    size_t bit{offset & 31U};
    while (count != 0U)
    {
        const size_t take{std::min<size_t>(count, 32U - bit)};
        const uint32_t mask{(take == 32U ? ~0U : ((0b1U << take) - 1U)) << bit};
        if (lit)
        {
            frame[word] |= mask;
        }
        else
        {
            frame[word] &= ~mask;
        }
        count -= take;
        ++word;
        bit = 0U;
    }
}

void DisplayService::fillColumn(uint8_t x, bool lit)
{
    for (size_t idx{static_cast<size_t>(x)}; idx < Display::grid::pixels; idx += Display::grid::columns)
    {
        setBit(idx, lit);
    }
    render = true;
}

void DisplayService::fillColumns(uint8_t minX, uint8_t columns, bool lit)
{
    for (size_t idx{static_cast<size_t>(minX)}; idx < Display::grid::pixels; idx += Display::grid::columns)
    {
        fillBits(idx, columns, lit);
    }
    render = true;
}

void DisplayService::fillFrame(bool lit)
{
    fillBits(0U, Display::grid::pixels, lit);
    render = true;
}

void DisplayService::fillRow(uint8_t y, bool lit)
{
    fillBits(y * Display::grid::columns, Display::grid::columns, lit);
    render = true;
}

void DisplayService::fillRows(size_t minY, size_t rows, bool lit)
{
    fillBits(minY * Display::grid::columns, rows * Display::grid::columns, lit);
    render = true;
}

void DisplayService::flush()
{
    if (!render)
    {
        return;
    }
    render = false;
    static_assert(Display::grid::columns == chips * 14U && Display::grid::rows == 9U);
    alignas(4U) std::array<std::array<uint8_t, 16U>, chips> buffer{};
    std::array<uint64_t, chips> tail{};
    const auto bytes{std::as_bytes(std::span{frame})};
    for (size_t y{0U}; y < Display::grid::rows; ++y)
    {
        const size_t bitOffset{y * Display::grid::columns};
        uint64_t row{0ULL};
        std::memcpy(&row, bytes.data() + (bitOffset >> 3U), 6U);
        row >>= (bitOffset & 7U);
        for (size_t chip{0U}; chip < chips; ++chip)
        {
            const uint32_t slice{static_cast<uint32_t>(row >> (chip * 14U))};
            buffer[chip][y] = static_cast<uint8_t>(slice);
            tail[chip] |= static_cast<uint64_t>((slice >> 8U) & 0x3FU) << (y * 6U);
        }
    }
    for (size_t chip{0U}; chip < chips; ++chip)
    {
        std::memcpy(&buffer[chip][9U], &tail[chip], 7U);
    }
    const uint32_t symbols{frame.back() >> (Display::grid::pixels & 31U)};
    buffer[0U][15U] |= static_cast<uint8_t>((symbols & 0b11U) << 6U);
    buffer[1U][15U] |= static_cast<uint8_t>(((symbols & 0b100U) << 4U) | ((symbols & 0b1'0000U) << 3U));
    buffer[2U][15U] |= static_cast<uint8_t>(((symbols & 0b1000U) << 3U) | ((symbols & 0b10'0000U) << 2U));
    for (size_t chip{0U}; chip < chips; ++chip)
    {
        uint16_t dirtyGrids{0U};
        for (size_t grid{0U}; grid < 16U; ++grid)
        {
            if (buffer[chip][grid] != vkBuffer[chip][grid])
            {
                dirtyGrids |= (1U << grid);
            }
        }
        if (dirtyGrids == 0U)
        {
            continue;
        }
        bool active{false};
        size_t idx{0U};
        auto &_txBuffer{txBuffer[chip][txBank[chip]]};
        for (size_t grid{0U}; grid < 16U; ++grid)
        {
            if (dirtyGrids & (1U << grid))
            {
                if (!active)
                {
                    _txBuffer[idx++] = static_cast<uint16_t>((0xC0U | grid) << 1U);
                    active = true;
                }
                _txBuffer[idx++] = static_cast<uint16_t>(buffer[chip][grid]) << 1U;
            }
            else if (active)
            {
                const uint16_t remaining{static_cast<uint16_t>(dirtyGrids >> grid)};
                if (std::countr_zero(remaining) <= 1)
                {
                    _txBuffer[idx++] = static_cast<uint16_t>(buffer[chip][grid]) << 1U;
                }
                else
                {
                    _txBuffer[idx++] = 1U;
                    active = false;
                    if (remaining == 0U)
                    {
                        break;
                    }
                }
            }
        }
        if (active)
        {
            _txBuffer[idx++] = 1U;
        }
        while (dma_channel_is_busy(chip))
        {
            tight_loop_contents();
        }
        dma_channel_transfer_from_buffer_now(chip, _txBuffer.data(), idx);
        txBank[chip] ^= 1U;
        vkBuffer[chip] = buffer[chip];
    }
    MirrorExtension::render = true;
    WebUiExtension::render = true;
}

DisplayService::Brightness DisplayService::getBrightness() { return brightness; }

uint32_t DisplayService::getManualRevision() { return manualRevision.load(std::memory_order_relaxed); }

bool DisplayService::isInitialized() { return initialized.load(std::memory_order_acquire); }

std::array<uint8_t, Display::grid::bytes> DisplayService::getFrame()
{
    return std::bit_cast<std::array<uint8_t, Display::grid::bytes>>(frame);
}

bool DisplayService::getPixel(size_t idx) { return (frame[idx >> 5U] & (0b1U << (idx & 31U))) != 0U; }

bool DisplayService::getPixel(uint8_t x, uint8_t y)
{
    return getPixel(static_cast<size_t>(x + (y * Display::grid::columns)));
}

bool DisplayService::getPixel(Symbol symbol) { return getPixel(static_cast<size_t>(symbol) + Display::grid::pixels); }

bool DisplayService::getPower() { return power; }

void DisplayService::invertFrame()
{
    for (size_t idx{0U}; idx < frame.size() - 1U; ++idx)
    {
        frame[idx] = ~frame[idx];
    }
    frame.back() ^= gridTailMask;
    render = true;
}

/**
 * @brief Adds the Home Assistant light component configuration to a discovery document.
 *
 * @param discovery Discovery document to update.
 * @param unique Prefix used to construct the component's unique identifier.
 */
void DisplayService::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view id{std::define_static_string(std::string{name} + "_light")};
    constexpr std::string_view displayStateTopic{
        std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    constexpr std::string_view displayCommandTopic{std::define_static_string(std::string{displayStateTopic} + "/set")};
    constexpr std::string_view modesStateTopic{
        std::define_static_string(std::string{MqttExtension::topicPrefix} + ModesService::name)};
    JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
    component[HomeAssistant::Abbreviations::brightness_command_template].set(R"({"brightness":{{value}}})");
    component[HomeAssistant::Abbreviations::brightness_command_topic].set(displayCommandTopic);
    component[HomeAssistant::Abbreviations::brightness_scale].set(8U);
    component[HomeAssistant::Abbreviations::brightness_state_topic].set(displayStateTopic);
    component[HomeAssistant::Abbreviations::brightness_value_template].set("{{value_json.brightness}}");
    component[HomeAssistant::Abbreviations::command_topic].set(displayCommandTopic);
    component[HomeAssistant::Abbreviations::effect_command_template].set(R"({"mode":"{{value}}"})");
    component[HomeAssistant::Abbreviations::effect_command_topic].set(
        std::define_static_string(std::string{modesStateTopic} + "/set"));
    JsonArray effects{component[HomeAssistant::Abbreviations::effect_list].to<JsonArray>()};
    for (const std::string_view effect : ModesService::getCollection())
    {
        effects.add(effect);
    }
    component[HomeAssistant::Abbreviations::effect_state_topic].set(modesStateTopic);
    component[HomeAssistant::Abbreviations::effect_value_template].set("{{value_json.mode}}");
    component[HomeAssistant::Abbreviations::icon].set("mdi:clock-digital");
    component[HomeAssistant::Abbreviations::name].set("");
    component[HomeAssistant::Abbreviations::on_command_type].set("brightness");
    component[HomeAssistant::Abbreviations::payload_off].set(R"({"power":false})");
    component[HomeAssistant::Abbreviations::payload_on].set(R"({"power":true})");
    component[HomeAssistant::Abbreviations::platform].set("light");
    component[HomeAssistant::Abbreviations::state_topic].set(displayStateTopic);
    component[HomeAssistant::Abbreviations::state_value_template].set(R"({"power":{{value_json.power|lower}}})");
    component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
}

void DisplayService::onReceive(JsonObjectConst payload, std::string_view source)
{
    if (payload["brightness"].is<uint8_t>())
    {
        setBrightness(static_cast<Brightness>(static_cast<uint8_t>(payload["brightness"].as<uint8_t>() - 1U)));
    }
    if (payload["power"].is<bool>())
    {
        setPower(payload["power"].as<bool>());
    }
}

void DisplayService::setBit(size_t idx, bool lit)
{
    const uint32_t mask{0b1U << (idx & 31U)};
    if (lit)
    {
        frame[idx >> 5U] |= mask;
    }
    else
    {
        frame[idx >> 5U] &= ~mask;
    }
}

/**
 * @brief Applies an automatic brightness level without changing power state or persisting it.
 *
 * Does not count as a manual adjustment. While the display is off only the level is stored; it takes effect when
 * the display is switched on again.
 *
 * @param _brightness Brightness level to apply.
 */
void DisplayService::applyBrightness(Brightness _brightness)
{
    if (_brightness == brightness)
    {
        return;
    }
    brightness = _brightness;
    if (power)
    {
        sendBrightness();
    }
    pending = true;
}

/**
 * @brief Re-applies the last manually set brightness level.
 */
void DisplayService::restoreBrightness() { applyBrightness(manualBrightness); }

/**
 * @brief Sets the brightness as a manual adjustment, persists it and switches the display on.
 *
 * Every call increments the manual revision so automatic brightness control can detect user input.
 *
 * @param _brightness Brightness level to set.
 */
void DisplayService::setBrightness(Brightness _brightness)
{
    manualRevision.fetch_add(1UL, std::memory_order_relaxed);
    if (_brightness != manualBrightness)
    {
        manualBrightness = _brightness;
        ConfigHandler::set(name, "brightness", manualBrightness);
    }
    if (_brightness == brightness)
    {
        if (!power)
        {
            setPower(true);
        }
        return;
    }
    power = true;
    brightness = _brightness;
    sendBrightness();
    pending = true;
}

void DisplayService::sendBrightness()
{
    const uint16_t command{static_cast<uint16_t>((0b1000'1000U | static_cast<uint16_t>(brightness)) << 1U)};
    for (size_t chip{0U}; chip < chips; ++chip)
    {
        auto &_txBuffer{txBuffer[chip][txBank[chip]]};
        _txBuffer[0U] = command;
        _txBuffer[1U] = 1U;
        while (dma_channel_is_busy(chip))
        {
            tight_loop_contents();
        }
        dma_channel_transfer_from_buffer_now(chip, _txBuffer.data(), 2U);
        txBank[chip] ^= 1U;
    }
}

void DisplayService::setFrame(std::span<const uint8_t, Display::grid::bytes> _frame)
{
    const uint32_t symbols{frame.back() & ~gridTailMask};
    std::memcpy(frame.data(), _frame.data(), Display::grid::bytes);
    frame.back() = (frame.back() & gridTailMask) | symbols;
    render = true;
}

void DisplayService::setPixel(size_t idx, bool lit)
{
    setBit(idx, lit);
    render = true;
}

void DisplayService::setPixel(uint8_t x, uint8_t y, bool lit)
{
    setBit(static_cast<size_t>(x + (y * Display::grid::columns)), lit);
    render = true;
}

void DisplayService::setPixel(Symbol symbol, bool lit)
{
    const size_t idx{static_cast<size_t>(symbol) + Display::grid::pixels};
    if (getPixel(idx) == lit)
    {
        return;
    }
    setBit(idx, lit);
    render = true;
#ifdef PIN_LED
    if (symbol == Symbol::STATUS)
    {
        digitalWrite(PIN_LED, lit ? PinStatus::HIGH : PinStatus::LOW);
    }
#endif // PIN_LED
}

void DisplayService::setPower(bool enable)
{
    if (enable == power)
    {
        return;
    }
    power = enable;
    const uint16_t command{
        static_cast<uint16_t>(power ? (0b1000'1000U | static_cast<uint16_t>(brightness)) << 1U : 0b1000'0000U << 1U)};
    for (size_t chip{0U}; chip < chips; ++chip)
    {
        auto &_txBuffer{txBuffer[chip][txBank[chip]]};
        _txBuffer[0U] = command;
        _txBuffer[1U] = 1U;
        while (dma_channel_is_busy(chip))
        {
            tight_loop_contents();
        }
        dma_channel_transfer_from_buffer_now(chip, _txBuffer.data(), 2U);
        txBank[chip] ^= 1U;
    }
    pending = true;
}

void DisplayService::transmit()
{
    JsonDocument doc{};
    doc["brightness"].set(static_cast<uint8_t>(brightness) + 1U);
    doc["power"].set(power);
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
