#include "services/DisplayService.h"

#include "constants/HomeAssistant.h"
#include "extensions/MirrorExtension.h"
#include "extensions/MqttExtension.h"
#include "extensions/WebSocketExtension.h"
#include "fonts/KortlinjeFont.h"
#include "handlers/ConfigHandler.h"
#include "handlers/TextHandler.h"
#include "pio/display.pio.h"
#include "services/DeviceService.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <hardware/clocks.h>
#include <hardware/dma.h>
#include <hardware/irq.h>
#include <hardware/sync.h>
#include <meta>
#include <string>

namespace Display
{
constexpr uint irq{0U};
constexpr uint offset{0U};
} // namespace Display

void DisplayService::configure()
{
    pio_add_program_at_offset(pio0, &display_program, Display::offset);
    pio_claim_sm_mask(pio0, chipMask);
    dma_claim_mask(chipMask);
}

void DisplayService::begin()
{
    static_assert(Display::irq == 0U);
    constexpr uint32_t divider{
        []() consteval -> uint32_t
        {
            constexpr uint32_t vkFreq{1'000'000U};
            constexpr uint64_t smFreq{static_cast<uint64_t>(vkFreq) * static_cast<uint64_t>(display_BIT_CYCLES)};
            return static_cast<uint32_t>((static_cast<uint64_t>(SYS_CLK_HZ) + smFreq - 1ULL) / smFreq);
        }()};
    pio_sm_config pioBase{display_program_get_default_config(Display::offset)};
    sm_config_set_clkdiv_int_frac8(&pioBase, divider, 0U);
    for (size_t chip{0U}; chip < chips; ++chip)
    {
        pio_sm_config pio{pioBase};
        sm_config_set_sideset_pin_base(&pio, sclk[chip]);
        sm_config_set_out_pin_base(&pio, sda[chip]);
        pio_sm_init(pio0, chip, Display::offset + display_offset_idle, &pio);
        const uint32_t mask{(0b1U << sda[chip]) | (0b1U << sclk[chip])};
        pio_sm_set_pins_with_mask(pio0, chip, mask, mask);
        pio_sm_set_pindirs_with_mask(pio0, chip, mask, mask);
        for (const uint pin : {sclk[chip], sda[chip]})
        {
            gpio_set_drive_strength(pin, gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
            gpio_set_pulls(pin, false, false);
            pio_gpio_init(pio0, pin);
        }
        dma_channel_config_t dma{dma_channel_get_default_config(chip)};
        channel_config_set_transfer_data_size(&dma, dma_channel_transfer_size::DMA_SIZE_16);
        channel_config_set_dreq(&dma, pio_get_dreq(pio0, chip, true));
        cmdBuffer[chip][1U] = cmdStop;
        txBuffer[chip][1U][0U] = static_cast<uint16_t>(0xC0U << 1U);
        txBuffer[chip][1U][17U] = cmdStop;
        dma_channel_configure(
            chip, &dma, &pio0->txf[chip], txBuffer[chip][1U].data(), txBuffer[chip][1U].size(), false);
    }
    auto &irq{dma_hw->irq_ctrl[Display::irq]};
    irq.ints = chipMask;
    hw_clear_bits(&irq.intf, cmdMask);
    irq_set_exclusive_handler(irq_num_rp2350::DMA_IRQ_0, &onIrq);
    irq_set_enabled(irq_num_rp2350::DMA_IRQ_0, true);
    pio_enable_sm_mask_in_sync(pio0, chipMask);
    dma_start_channel_mask(chipMask);
    const KortlinjeFont font{};
    TextHandler("Hej! ♥", font).draw();
    ConfigHandler::get(name, "brightness", brightness);
    setPower(true);
    flush();
}

void DisplayService::handle0()
{
    if (pending.exchange(false, std::memory_order_acquire))
    {
        transmit();
    }
}

void DisplayService::drawCircleOutline(float x, float y, float radius, bool lit)
{
    const float radiusSq{radius * radius};
    const float outerSqBase{radiusSq + radius};
    const float innerSqBase{radiusSq - radius};
    const float outerRadius{std::sqrtf(outerSqBase)};
    const int minY{std::max(0, static_cast<int>(std::floorf(y - outerRadius)) + 1)};
    const int maxY{std::min(static_cast<int>(Display::grid::maxY), static_cast<int>(std::ceilf(y + outerRadius)) - 1)};
    for (int _y{minY}; _y <= maxY; ++_y)
    {
        const float dy{static_cast<float>(_y) - y};
        const float dySq{dy * dy};
        const float outerSq{outerSqBase - dySq};
        if (outerSq <= 0.F)
        {
            continue;
        }
        const float outerX{std::sqrtf(outerSq)};
        const int left{static_cast<int>(std::floorf(x - outerX)) + 1};
        const int right{static_cast<int>(std::ceilf(x + outerX)) - 1};
        const float innerSq{innerSqBase - dySq};
        if (innerSq < 0.F)
        {
            fillRowSpan(static_cast<size_t>(_y), left, right, lit);
        }
        else
        {
            const float innerX{std::sqrtf(innerSq)};
            fillRowSpan(static_cast<size_t>(_y), left, static_cast<int>(std::ceilf(x - innerX)) - 1, lit);
            fillRowSpan(static_cast<size_t>(_y), static_cast<int>(std::floorf(x + innerX)) + 1, right, lit);
        }
    }
    render = true;
}

void DisplayService::drawCircleSolid(float x, float y, float radius, bool lit)
{
    const float radiusSq{radius * radius};
    const int minY{std::max(0, static_cast<int>(std::ceilf(y - radius)))};
    const int maxY{std::min(static_cast<int>(Display::grid::maxY), static_cast<int>(std::floorf(y + radius)))};
    for (int _y{minY}; _y <= maxY; ++_y)
    {
        const float yDistance{static_cast<float>(_y) - y};
        const float xDistance{std::sqrtf(std::max(0.F, radiusSq - (yDistance * yDistance)))};
        fillRowSpan(static_cast<size_t>(_y),
                    static_cast<int>(std::ceilf(x - xDistance)),
                    static_cast<int>(std::floorf(x + xDistance)),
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
    const size_t topOffset{minY * Display::grid::columns};
    const size_t bottomOffset{maxY * Display::grid::columns};
    fillBits(minX + topOffset, columns, lit);
    fillBits(minX + bottomOffset, columns, lit);
    const size_t maxX{minX + columns - 1U};
    for (size_t rowOffset{topOffset + Display::grid::columns}; rowOffset < bottomOffset;
         rowOffset += Display::grid::columns)
    {
        setBit(minX + rowOffset, lit);
        setBit(maxX + rowOffset, lit);
    }
    render = true;
}

void DisplayService::drawRectangleSolid(uint8_t minX, uint8_t columns, uint8_t minY, uint8_t maxY, bool lit)
{
    const size_t end{static_cast<size_t>(minX) + (static_cast<size_t>(maxY) * Display::grid::columns)};
    for (size_t idx{static_cast<size_t>(minX) + (static_cast<size_t>(minY) * Display::grid::columns)}; idx <= end;
         idx += Display::grid::columns)
    {
        fillBits(idx, columns, lit);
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
        const uint32_t mask{(~0U >> (32U - take)) << bit};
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

void DisplayService::fillColumn(uint8_t x, bool lit) { drawLineVertical(x, 0U, Display::grid::maxY, lit); }

void DisplayService::fillColumns(uint8_t minX, uint8_t columns, bool lit)
{
    drawRectangleSolid(minX, columns, 0U, Display::grid::maxY, lit);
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

void DisplayService::fillRowSpan(size_t y, int minX, int maxX, bool lit)
{
    const int lo{std::max(0, minX)};
    const int hi{std::min(static_cast<int>(Display::grid::maxX), maxX)};
    if (lo <= hi)
    {
        fillBits(static_cast<size_t>(lo) + (y * Display::grid::columns), static_cast<size_t>(hi - lo) + 1U, lit);
    }
}

void DisplayService::flush()
{
    if (!power.load(std::memory_order_acquire) || !render.load(std::memory_order_relaxed))
    {
        return;
    }
    static_cast<void>(render.exchange(false, std::memory_order_acquire));
    alignas(4U) std::array<std::array<uint8_t, 16U>, chips> buffer{};
    const uint32_t symbols{frame.back() >> (Display::grid::pixels & 31U)};
    std::array<uint64_t, chips> tail{
        symbols & 0b11U,
        ((symbols >> 2U) & 0b1U) | ((symbols >> 3U) & 0b10U),
        ((symbols >> 3U) & 0b1U) | ((symbols >> 4U) & 0b10U),
    };
    const auto bytes{std::as_bytes(std::span{frame})};
    for (size_t y{Display::grid::rows}; y-- != 0U;)
    {
        const size_t bitOffset{y * Display::grid::columns};
        uint64_t row{0ULL};
        std::memcpy(&row, bytes.data() + (bitOffset >> 3U), 6U);
        row >>= (bitOffset & 7U);
        static_assert(chips == 3U);
#pragma GCC unroll 3
        for (size_t chip{0U}; chip < chips; ++chip)
        {
            const uint32_t slice{static_cast<uint32_t>(row >> (chip * 14U))};
            buffer[chip][y] = static_cast<uint8_t>(slice);
            tail[chip] = (tail[chip] << 6U) | ((slice >> 8U) & 0x3FU);
        }
    }
    bool deferred{false};
    bool flushed{false};
    for (size_t chip{0U}; chip < chips; ++chip)
    {
        const uint64_t hi{(tail[chip] << 8U) | buffer[chip][8U]};
        std::memcpy(&buffer[chip][8U], &hi, sizeof(hi));
        uint32_t dirtyGrids{0U};
        for (size_t word{0U}; word < 4U; ++word)
        {
            uint32_t nextWord{};
            uint32_t prevWord{};
            std::memcpy(&nextWord, &buffer[chip][word * 4U], sizeof(nextWord));
            std::memcpy(&prevWord, &vkBuffer[chip][word * 4U], sizeof(prevWord));
            if (const uint32_t diff{nextWord ^ prevWord}; diff != 0U)
            {
                const uint32_t nz{(((diff & 0x7F7F'7F7FU) + 0x7F7F'7F7FU) | diff) & 0x8080'8080U};
                dirtyGrids |= ((nz * 0x20'4081U) >> 28U) << (word * 4U);
            }
        }
        if (dirtyGrids == 0U)
        {
            continue;
        }
        if (pendingTx[chip].load(std::memory_order_relaxed) != 0U)
        {
            deferred = true;
            continue;
        }
        const uint8_t bank{txBank[chip]};
        size_t idx{0U};
        auto &_txBuffer{txBuffer[chip][bank]};
        uint32_t mask{dirtyGrids | ((dirtyGrids << 1U) & (dirtyGrids >> 1U))};
        while (mask != 0U)
        {
            const size_t start{static_cast<size_t>(std::countr_zero(mask))};
            const uint32_t next{mask + (1U << start)};
            const size_t end{static_cast<size_t>(std::countr_zero(next))};
            _txBuffer[idx++] = static_cast<uint16_t>((0xC0U | start) << 1U);
            for (size_t grid{start}; grid < end; ++grid)
            {
                _txBuffer[idx++] = static_cast<uint16_t>(buffer[chip][grid] << 1U);
            }
            _txBuffer[idx++] = cmdStop;
            mask &= next;
        }
        txBank[chip] ^= 1U;
        vkBuffer[chip] = buffer[chip];
        const uint32_t irqState{save_and_disable_interrupts()};
        if (chipCmd[chip] == 0U && !dma_channel_is_busy(chip))
        {
            dma_channel_acknowledge_irq0(chip);
            dma_channel_transfer_from_buffer_now(chip, _txBuffer.data(), idx);
        }
        else
        {
            pendingTx[chip].store(static_cast<uint8_t>((bank << 7U) | idx), std::memory_order_relaxed);
            dma_channel_set_irq0_enabled(chip, true);
        }
        restore_interrupts(irqState);
        flushed = true;
    }
    if (deferred)
    {
        render.store(true, std::memory_order_release);
    }
    if (flushed)
    {
        MirrorExtension::render = true;
        WebSocketExtension::render = true;
    }
}

DisplayService::Brightness DisplayService::getBrightness() { return brightness; }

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

bool DisplayService::getPower() { return power.load(std::memory_order_acquire); }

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
    component[HomeAssistant::Abbreviations::brightness_command_template].set(
        R"({"brightness":{{[1,1,2,2,3,3,3,3,4,4,4,5,6,7,8][value|int]}}})");
    component[HomeAssistant::Abbreviations::brightness_command_topic].set(displayCommandTopic);
    component[HomeAssistant::Abbreviations::brightness_scale].set(14U);
    component[HomeAssistant::Abbreviations::brightness_state_topic].set(displayStateTopic);
    component[HomeAssistant::Abbreviations::brightness_value_template].set(
        "{{[1,2,4,10,11,12,13,14][value_json.brightness-1]}}");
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

void __time_critical_func(DisplayService::onIrq)()
{
    auto &irq{dma_hw->irq_ctrl[Display::irq]};
    uint32_t status{irq.ints};
    if (status & cmdMask)
    {
        hw_clear_bits(&irq.intf, cmdMask);
        if (const uint16_t cmd{pendingCommand.exchange(0U, std::memory_order_acq_rel)}; cmd != 0U)
        {
            uint32_t enableMask{0U};
            for (size_t chip{0U}; chip < chips; ++chip)
            {
                chipCmd[chip] = cmd;
                const uint32_t bit{1U << chip};
                if (!dma_channel_is_busy(chip))
                {
                    status |= bit;
                }
                else
                {
                    enableMask |= bit;
                }
            }
            if (enableMask != 0U)
            {
                hw_set_bits(&irq.inte, enableMask);
            }
        }
    }
    status &= chipMask;
    if (status == 0U)
    {
        return;
    }
    irq.ints = status;
    while (status != 0U)
    {
        const uint chip{static_cast<uint>(std::countr_zero(status))};
        const uint32_t bit{1U << chip};
        status &= status - 1U;
        const uint16_t *src{nullptr};
        uint32_t count{0U};
        if (const uint16_t cmd{chipCmd[chip]}; cmd != 0U)
        {
            chipCmd[chip] = 0U;
            cmdBuffer[chip][0U] = cmd;
            if (pendingTx[chip].load(std::memory_order_relaxed) == 0U)
            {
                hw_clear_bits(&irq.inte, bit);
            }
            src = cmdBuffer[chip].data();
            count = 2U;
        }
        else if (const uint8_t packed{pendingTx[chip].load(std::memory_order_relaxed)}; packed != 0U)
        {
            pendingTx[chip].store(0U, std::memory_order_relaxed);
            hw_clear_bits(&irq.inte, bit);
            src = txBuffer[chip][packed >> 7U].data();
            count = packed & 0x7FU;
        }
        else
        {
            hw_clear_bits(&irq.inte, bit);
            continue;
        }
        dma_channel_transfer_from_buffer_now(chip, src, count);
    }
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
 * @brief Sets the display brightness.
 *
 * When `wake` is true (manual adjustment), the display is switched on and the level is persisted to flash.
 * When `wake` is false (autonomous adjustment), power state and flash are left untouched.
 *
 * @param _brightness Brightness level to set.
 * @param wake Whether to wake the display and persist the level.
 */
void DisplayService::setBrightness(Brightness _brightness, bool wake)
{
    if (_brightness == brightness)
    {
        if (wake && !power.load(std::memory_order_relaxed))
        {
            setPower(true);
        }
        return;
    }
    brightness = _brightness;
    if (wake)
    {
        power.store(true, std::memory_order_release);
    }
    if (power.load(std::memory_order_relaxed))
    {
        pendingCommand.store(static_cast<uint16_t>((0b1000'1000U | static_cast<uint16_t>(brightness)) << 1U),
                             std::memory_order_release);
        hw_set_bits(&dma_hw->irq_ctrl[Display::irq].intf, cmdMask);
    }
    if (wake)
    {
        ConfigHandler::set(name, "brightness", brightness);
    }
    pending.store(true, std::memory_order_release);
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
    static_assert(leds - Display::grid::pixels <= 32U);
    static_assert(std::meta::enumerators_of(^^Symbol).size() == leds - Display::grid::pixels);
    const uint32_t mask{1U << ((Display::grid::pixels & 31U) + static_cast<size_t>(symbol))};
    const uint32_t next{lit ? (frame.back() | mask) : (frame.back() & ~mask)};
    if (next != frame.back())
    {
        frame.back() = next;
        render = true;
    }
}

void DisplayService::setPower(bool enable)
{
    if (enable == power.load(std::memory_order_relaxed))
    {
        return;
    }
    power.store(enable, std::memory_order_release);
    pendingCommand.store(
        static_cast<uint16_t>(enable ? (0b1000'1000U | static_cast<uint16_t>(brightness)) << 1U : 0b1000'0000U << 1U),
        std::memory_order_release);
    hw_set_bits(&dma_hw->irq_ctrl[Display::irq].intf, cmdMask);
    pending.store(true, std::memory_order_release);
}

void DisplayService::transmit()
{
    JsonDocument doc{};
    doc["brightness"].set(static_cast<uint8_t>(brightness) + 1U);
    doc["power"].set(power.load(std::memory_order_relaxed));
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
