#include "extensions/ButtonExtension.h"

#include "extensions/AlarmExtension.h"
#include "extensions/PlaylistExtension.h"
#include "services/DisplayService.h"

#include <algorithm>
#include <hardware/adc.h>
#include <hardware/dma.h>
#include <hardware/irq.h>
#include <iterator>
#include <pico/platform.h>

namespace Button
{
constexpr uint dmaDiscard{5U};
constexpr uint dmaSample{dmaDiscard + 1U};
constexpr uint32_t dmaMask{(0b1U << dmaDiscard) | (0b1U << dmaSample)};
constexpr uint32_t discardCount{2U};
constexpr uint32_t minIdle{ButtonExtension::samples * (0b1U << 11U)};
constexpr float divider{7'499.F};

alignas(4U) uint32_t sink{0U};
} // namespace Button

void ButtonExtension::configure() { dma_claim_mask(Button::dmaMask); }

void ButtonExtension::begin()
{
    adc_init();
    adc_gpio_init(Kortlinje::pin::button_rear);
    adc_gpio_init(Kortlinje::pin::button_top);
    adc_fifo_setup(true, true, 1U, false, false);
    adc_set_clkdiv(Button::divider);
    dma_channel_config_t discardConfig{dma_channel_get_default_config(Button::dmaDiscard)};
    channel_config_set_read_increment(&discardConfig, false);
    channel_config_set_write_increment(&discardConfig, false);
    channel_config_set_dreq(&discardConfig, dreq_num_rp2350::DREQ_ADC);
    channel_config_set_transfer_data_size(&discardConfig, dma_channel_transfer_size::DMA_SIZE_32);
    channel_config_set_irq_quiet(&discardConfig, true);
    channel_config_set_sniff_enable(&discardConfig, false);
    channel_config_set_chain_to(&discardConfig, Button::dmaSample);
    dma_channel_configure(
        Button::dmaDiscard, &discardConfig, &Button::sink, &adc_hw->fifo, Button::discardCount, false);
    dma_channel_config_t sampleConfig{dma_channel_get_default_config(Button::dmaSample)};
    channel_config_set_read_increment(&sampleConfig, false);
    channel_config_set_write_increment(&sampleConfig, false);
    channel_config_set_dreq(&sampleConfig, dreq_num_rp2350::DREQ_ADC);
    channel_config_set_transfer_data_size(&sampleConfig, dma_channel_transfer_size::DMA_SIZE_32);
    channel_config_set_sniff_enable(&sampleConfig, true);
    dma_channel_configure(Button::dmaSample, &sampleConfig, &Button::sink, &adc_hw->fifo, samples, false);
    dma_sniffer_enable(Button::dmaSample, DMA_SNIFF_CTRL_CALC_VALUE_SUM, true);
    dma_sniffer_set_byte_swap_enabled(false);
    dma_sniffer_set_output_invert_enabled(false);
    dma_sniffer_set_output_reverse_enabled(false);
    irq_set_exclusive_handler(irq_num_rp2350::DMA_IRQ_1, &onIrq);
    dma_channel_set_irq1_enabled(Button::dmaSample, true);
    irq_set_enabled(irq_num_rp2350::DMA_IRQ_1, true);
    startScan();
}

void ButtonExtension::handle()
{
    if (rear.ready)
    {
        rear.ready = false;
        if (rear.state != ButtonPress::SET)
        {
            process(rear.state);
        }
    }
    else if (top.ready)
    {
        top.ready = false;
        process(top.state);
    }
}

void __time_critical_func(ButtonExtension::startScan)()
{
    adc_run(false);
    adc_fifo_drain();
    adc_select_input(active->input);
    dma_sniffer_set_data_accumulator(0U);
    dma_channel_start(Button::dmaDiscard);
    adc_run(true);
}

void __time_critical_func(ButtonExtension::onIrq)()
{
    dma_channel_acknowledge_irq1(Button::dmaSample);
    const uint32_t sum{dma_sniffer_get_data_accumulator()};
    Ladder &ladder{*active};
    active = (active == &rear) ? &top : &rear;
    startScan();
    ButtonPress next{ButtonPress::UNKNOWN};
    if (ladder.idle == 0U || sum > ladder.idle)
    {
        if (sum >= Button::minIdle)
        {
            ladder.idle = sum;
            ladder.high = (sum * 3U) / 4U;
            ladder.medium = (sum * 2U) / 3U;
            ladder.low = sum / 2U;
            ladder.margin = (ladder.high - ladder.medium) / 3U;
        }
    }
    else if (sum >= ladder.idle - ladder.margin)
    {
        next = ButtonPress::NONE;
    }
    else if (sum >= ladder.high - ladder.margin && sum <= ladder.high + ladder.margin)
    {
        next = ladder._high;
    }
    else if (sum >= ladder.medium - ladder.margin && sum <= ladder.medium + ladder.margin)
    {
        next = ladder._medium;
    }
    else if (sum >= ladder.low - ladder.margin && sum <= ladder.low + ladder.margin)
    {
        next = ladder._low;
    }
    else if (sum <= ladder.margin)
    {
        next = ladder._zero;
    }
    const ButtonPress prev{ladder.state};
    ladder.state = next;
    if (next == ButtonPress::NONE)
    {
        if (prev == ButtonPress::NONE)
        {
            ladder.pressed = false;
        }
    }
    else if (next != ButtonPress::UNKNOWN && !ladder.pressed && next == prev)
    {
        ladder.pressed = true;
        ladder.ready = true;
    }
}

uint32_t ButtonExtension::readSamples(uint input)
{
    adc_fifo_drain();
    adc_select_input(input);
    dma_channel_acknowledge_irq1(Button::dmaSample);
    dma_sniffer_set_data_accumulator(0U);
    dma_channel_start(Button::dmaDiscard);
    adc_run(true);
    while (!dma_channel_get_irq1_status(Button::dmaSample))
    {
        tight_loop_contents();
    }
    adc_run(false);
    dma_channel_acknowledge_irq1(Button::dmaSample);
    adc_fifo_drain();
    return dma_sniffer_get_data_accumulator();
}

void ButtonExtension::releaseAdc()
{
    adc_fifo_setup(true, true, 1U, false, false);
    adc_set_clkdiv(Button::divider);
    dma_channel_acknowledge_irq1(Button::dmaDiscard);
    dma_channel_acknowledge_irq1(Button::dmaSample);
    irq_clear(irq_num_rp2350::DMA_IRQ_1);
    startScan();
    irq_set_enabled(irq_num_rp2350::DMA_IRQ_1, true);
}

bool ButtonExtension::tryAcquireAdc(bool force)
{
    irq_set_enabled(irq_num_rp2350::DMA_IRQ_1, false);
    if (!force && (rear.pressed || top.pressed || rear.state != ButtonPress::NONE || top.state != ButtonPress::NONE))
    {
        irq_set_enabled(irq_num_rp2350::DMA_IRQ_1, true);
        return false;
    }
    adc_run(false);
    while ((adc_hw->cs & ADC_CS_READY_BITS) == 0U)
    {
        tight_loop_contents();
    }
    hw_clear_bits(&dma_channel_hw_addr(Button::dmaDiscard)->al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    hw_clear_bits(&dma_channel_hw_addr(Button::dmaSample)->al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    dma_channel_abort(Button::dmaDiscard);
    dma_channel_abort(Button::dmaSample);
    dma_channel_acknowledge_irq1(Button::dmaDiscard);
    dma_channel_acknowledge_irq1(Button::dmaSample);
    irq_clear(irq_num_rp2350::DMA_IRQ_1);
    hw_set_bits(&dma_channel_hw_addr(Button::dmaDiscard)->al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    hw_set_bits(&dma_channel_hw_addr(Button::dmaSample)->al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    adc_fifo_drain();
    adc_set_clkdiv(0.F);
    if (force)
    {
        rear.ready = false;
        top.ready = false;
        rear.state = ButtonPress::UNKNOWN;
        top.state = ButtonPress::UNKNOWN;
    }
    return true;
}

void ButtonExtension::process(ButtonPress button)
{
    switch (button)
    {
    case ButtonPress::ALARM:
        alarm();
        break;
    case ButtonPress::BRIGHTNESS:
        brightness();
        break;
    case ButtonPress::SET:
        config();
        break;
    case ButtonPress::CYCLE:
        cycle();
        break;
    case ButtonPress::DISMISS:
        dismiss();
        break;
    case ButtonPress::DOWN:
        minus();
        break;
    case ButtonPress::UP:
        plus();
        break;
    case ButtonPress::SNOOZE:
        snooze();
        break;
    default:
        break;
    }
}

void ButtonExtension::alarm()
{
    const bool alarm1{AlarmExtension::isArmed1()};
    const bool alarm2{AlarmExtension::isArmed2()};
    AlarmExtension::setArming1(!alarm1);
    AlarmExtension::setArming2(alarm1 != alarm2);
}

void ButtonExtension::brightness() { DisplayService::setPower(!DisplayService::getPower()); }

void ButtonExtension::config() {}

void ButtonExtension::cycle()
{
    DisplayService::getPower() ? PlaylistExtension::setPlay(!PlaylistExtension::isPlaying())
                               : DisplayService::setPower(true);
}

void ButtonExtension::dismiss() { AlarmExtension::dismiss(); }

void ButtonExtension::minus()
{
    if (!DisplayService::getPower())
    {
        DisplayService::setPower(true);
        return;
    }
    const auto step{std::ranges::lower_bound(steps, DisplayService::getBrightness())};
    if (step != steps.begin())
    {
        DisplayService::setBrightness(*std::prev(step));
    }
}

void ButtonExtension::plus()
{
    if (!DisplayService::getPower())
    {
        DisplayService::setPower(true);
        return;
    }
    const auto step{std::ranges::upper_bound(steps, DisplayService::getBrightness())};
    if (step != steps.end())
    {
        DisplayService::setBrightness(*step);
    }
}

void ButtonExtension::snooze() { AlarmExtension::snooze(); }
