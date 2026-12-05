#include "extensions/ButtonExtension.h"

#include "extensions/AlarmExtension.h"
#include "extensions/PlaylistExtension.h"
#include "services/DisplayService.h"
#include "services/ModesService.h"

#include <Arduino.h>
#include <hardware/adc.h>
#include <hardware/irq.h>
#include <pico/platform.h>

namespace Button
{
constexpr uint32_t bursts{0b1U << 3U};
constexpr uint dma15{NUM_DMA_CHANNELS - 1U};
constexpr float divider{static_cast<float>(0xFFFFU)};
} // namespace Button

void ButtonExtension::configure() { dma_channel_claim(Button::dma15); }

void ButtonExtension::begin()
{
    adc_init();
    adc_gpio_init(Kortlinje::pin::button_rear);
    adc_gpio_init(Kortlinje::pin::button_top);
    adc_select_input(Kortlinje::pin::button_rear - __FIRSTANALOGGPIO);
    adc_fifo_setup(true, true, 1U, false, false);
    adc_set_clkdiv(Button::divider);
    dma_channel_config_t config{dma_channel_get_default_config(Button::dma15)};
    channel_config_set_read_increment(&config, false);
    channel_config_set_write_increment(&config, false);
    channel_config_set_dreq(&config, dreq_num_rp2350::DREQ_ADC);
    channel_config_set_transfer_data_size(&config, dma_channel_transfer_size::DMA_SIZE_16);
    irq_set_exclusive_handler(irq_num_rp2350::DMA_IRQ_0, &onInterrupt);
    irq_set_enabled(irq_num_rp2350::DMA_IRQ_0, true);
    dma_channel_set_irq0_enabled(Button::dma15, true);
    dma_channel_configure(Button::dma15, &config, &raw, &adc_hw->fifo, Button::bursts, true);
    adc_run(true);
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

void __time_critical_func(ButtonExtension::onInterrupt)()
{
    dma_channel_acknowledge_irq0(Button::dma15);
    Ladder &ladder{*active};
    const ButtonPress _state{ladder.state};
    const uint16_t _raw{raw};
    if (_raw >= ladder.idle - ladder.margin && _raw <= ladder.idle)
    {
        ladder.state = ButtonPress::NONE;
        if (ladder.state == _state)
        {
            ladder.pressed = false;
        }
    }
    else if (_raw >= ladder.high - ladder.margin && _raw <= ladder.high + ladder.margin)
    {
        ladder.state = ladder._high;
        if (!ladder.pressed && ladder.state == _state)
        {
            ladder.pressed = true;
            ladder.ready = true;
        }
    }
    else if (_raw >= ladder.medium - ladder.margin && _raw <= ladder.medium + ladder.margin)
    {
        ladder.state = ladder._medium;
        if (!ladder.pressed && ladder.state == _state)
        {
            ladder.pressed = true;
            ladder.ready = true;
        }
    }
    else if (_raw >= ladder.low - ladder.margin && _raw <= ladder.low + ladder.margin)
    {
        ladder.state = ladder._low;
        if (!ladder.pressed && ladder.state == _state)
        {
            ladder.pressed = true;
            ladder.ready = true;
        }
    }
    else if (_raw <= ladder.margin)
    {
        ladder.state = ladder._zero;
        if (!ladder.pressed && ladder.state == _state)
        {
            ladder.pressed = true;
            ladder.ready = true;
        }
    }
    else
    {
        ladder.state = ButtonPress::UNKNOWN;
        if (_raw > ladder.idle)
        {
            ladder.idle = _raw;
            ladder.high = ladder.idle * 3U / 4U;
            ladder.medium = ladder.idle * 2U / 3U;
            ladder.low = ladder.idle / 2U;
            ladder.margin = static_cast<uint8_t>((ladder.high - ladder.medium) / 3U);
        }
    }
    active = (active == &rear) ? &top : &rear;
    adc_select_input(active->pin - __FIRSTANALOGGPIO);
    dma_channel_set_trans_count(Button::dma15, Button::bursts, true);
}

void ButtonExtension::releaseAdc()
{
    adc_select_input(active->pin - __FIRSTANALOGGPIO);
    adc_fifo_setup(true, true, 1U, false, false);
    adc_fifo_drain();
    adc_set_clkdiv(Button::divider);
    dma_channel_acknowledge_irq0(Button::dma15);
    irq_clear(irq_num_rp2350::DMA_IRQ_0);
    irq_set_enabled(irq_num_rp2350::DMA_IRQ_0, true);
    dma_channel_set_trans_count(Button::dma15, Button::bursts, true);
    adc_run(true);
}

bool ButtonExtension::tryAcquireAdc(bool force)
{
    irq_set_enabled(irq_num_rp2350::DMA_IRQ_0, false);
    if (!force && (rear.pressed || top.pressed || rear.state != ButtonPress::NONE || top.state != ButtonPress::NONE))
    {
        irq_set_enabled(irq_num_rp2350::DMA_IRQ_0, true);
        return false;
    }
    adc_run(false);
    while ((adc_hw->cs & ADC_CS_READY_BITS) == 0U)
    {
        tight_loop_contents();
    }
    dma_channel_abort(Button::dma15);
    dma_channel_acknowledge_irq0(Button::dma15);
    irq_clear(irq_num_rp2350::DMA_IRQ_0);
    adc_fifo_drain();
    if (force)
    {
        rear.ready = false;
        top.ready = false;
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
    const auto brightness{static_cast<uint8_t>(DisplayService::getBrightness())};
    if (brightness != 0U)
    {
        DisplayService::setBrightness(static_cast<DisplayService::Brightness>(brightness - 1U));
    }
}

void ButtonExtension::plus()
{
    if (!DisplayService::getPower())
    {
        DisplayService::setPower(true);
        return;
    }
    const DisplayService::Brightness _brightness{DisplayService::getBrightness()};
    if (_brightness != DisplayService::Brightness::DUTY14)
    {
        DisplayService::setBrightness(
            static_cast<DisplayService::Brightness>(static_cast<unsigned int>(_brightness) + 1U));
    }
}

void ButtonExtension::snooze() { AlarmExtension::snooze(); }
