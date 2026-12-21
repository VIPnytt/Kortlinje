#include "extensions/ClimateExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/Kortlinje.h"
#include "extensions/MqttExtension.h"
#include "modes/HumidityMode.h"
#include "modes/TemperatureMode.h"
#include "pio/climate.pio.h"
#include "services/ConnectivityService.h"
#include "services/DeviceService.h"

#include <array>
#include <hardware/dma.h>
#include <hardware/irq.h>
#include <hardware/pio.h>
#include <string>

namespace Climate
{
constexpr uint8_t headerByte{0xA5U};

struct alignas(8U) CheckFrame
{
    uint32_t rawPayload{0U};
    std::array<uint8_t, 4U> header{static_cast<uint8_t>(~headerByte) - 4U, 0U, 0U, 0U};
};
static_assert(sizeof(CheckFrame) == 8U);

constexpr uint dmaConfig{7U};
constexpr uint dmaSample{dmaConfig + 1U};
constexpr uint dmaChecksum{dmaSample + 1U};
constexpr uint dmaPop{dmaChecksum + 1U};
constexpr uint dmaCache{dmaPop + 1U};
constexpr uint offsetSample{0U};
constexpr uint offsetChecksum{offsetSample + climate_sample_program.length};
constexpr uint offsetCache{offsetChecksum + climate_check_program.length};
static_assert(offsetCache + climate_cache_program.length <= PIO_INSTRUCTION_COUNT);
constexpr uint smSample{0U};
constexpr uint smCheck{1U};
constexpr uint smCache{2U};
constexpr uint32_t dmaMask{(0b1U << dmaConfig) | (0b1U << dmaSample) | (0b1U << dmaChecksum) | (0b1U << dmaPop) |
                           (0b1U << dmaCache)};
constexpr uint32_t smMask{(0b1U << smSample) | (0b1U << smCheck) | (0b1U << smCache)};

constexpr uint32_t framePulses{40U};
constexpr uint32_t sampleHz{15'794U};
constexpr uint32_t restLoops{(((0b1U << 4U) * sampleHz) / static_cast<uint32_t>(climate_sample_REST_CYCLES)) - 1U};
static_assert(climate_sample_PULSE_BITS + climate_sample_REST_BITS == 32);
static_assert(framePulses < (0b1U << static_cast<uint32_t>(climate_sample_PULSE_BITS)));
static_assert(restLoops < (0b1U << static_cast<uint32_t>(climate_sample_REST_BITS)));
static_assert(((restLoops + 1U) * static_cast<uint32_t>(climate_sample_WAIT_CYCLES)) > ((sampleHz * 55U) / 100U));

alignas(4U) constexpr uint32_t sampleConfig{
    (restLoops << static_cast<uint32_t>(climate_sample_PULSE_BITS)) | framePulses,
};
CheckFrame checkFrame{};
alignas(4U) uint32_t discard{0U};
} // namespace Climate

void ClimateExtension::configure()
{
    pio_add_program_at_offset(pio1, &climate_sample_program, Climate::offsetSample);
    pio_add_program_at_offset(pio1, &climate_check_program, Climate::offsetChecksum);
    pio_add_program_at_offset(pio1, &climate_cache_program, Climate::offsetCache);
    pio_claim_sm_mask(pio1, Climate::smMask);
    dma_claim_mask(Climate::dmaMask);
}

void ClimateExtension::begin()
{
    {
        pio_sm_config pioSample{climate_sample_program_get_default_config(Climate::offsetSample)};
        sm_config_set_sideset_pin_base(&pioSample, Kortlinje::pin::climate_en);
        sm_config_set_in_pin_base(&pioSample, Kortlinje::pin::climate_pdm);
        sm_config_set_jmp_pin(&pioSample, Kortlinje::pin::climate_pdm);
        sm_config_set_clkdiv_int_frac8(&pioSample, SYS_CLK_HZ / Climate::sampleHz, 0U);
        gpio_set_drive_strength(Kortlinje::pin::climate_en, gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
        gpio_set_pulls(Kortlinje::pin::climate_en, false, true);
        gpio_set_pulls(Kortlinje::pin::climate_pdm, false, true);
        pio_sm_init(pio1, Climate::smSample, Climate::offsetSample + climate_sample_offset_start, &pioSample);
        pio_sm_set_pins_with_mask(pio1, Climate::smSample, 0U, 0b1U << Kortlinje::pin::climate_en);
        pio_sm_set_consecutive_pindirs(pio1, Climate::smSample, Kortlinje::pin::climate_en, 1U, true);
        pio_sm_set_consecutive_pindirs(pio1, Climate::smSample, Kortlinje::pin::climate_pdm, 1U, false);
        pio_gpio_init(pio1, Kortlinje::pin::climate_en);
        pio_gpio_init(pio1, Kortlinje::pin::climate_pdm);
    }
    {
        pio_sm_config pioChecksum{climate_check_program_get_default_config(Climate::offsetChecksum)};
        sm_config_set_clkdiv_int_frac8(&pioChecksum, 0b1U << 6U, 0U);
        pio_sm_init(pio1, Climate::smCheck, Climate::offsetChecksum, &pioChecksum);
    }
    {
        const pio_sm_config pioCache{climate_cache_program_get_default_config(Climate::offsetCache)};
        pio_sm_init(pio1, Climate::smCache, Climate::offsetCache + climate_cache_wrap_target, &pioCache);
    }
    {
        dma_channel_config_t dmaConfig{dma_channel_get_default_config(Climate::dmaConfig)};
        channel_config_set_transfer_data_size(&dmaConfig, dma_channel_transfer_size::DMA_SIZE_32);
        channel_config_set_read_increment(&dmaConfig, false);
        channel_config_set_write_increment(&dmaConfig, false);
        channel_config_set_dreq(&dmaConfig, pio_get_dreq(pio1, Climate::smSample, true));
        dma_channel_configure(Climate::dmaConfig,
                              &dmaConfig,
                              &pio1->txf[Climate::smSample],
                              &Climate::sampleConfig,
                              dma_encode_endless_transfer_count(),
                              true);
    }
    {
        {
            dma_channel_config_t dmaSample{dma_channel_get_default_config(Climate::dmaSample)};
            channel_config_set_transfer_data_size(&dmaSample, dma_channel_transfer_size::DMA_SIZE_32);
            channel_config_set_read_increment(&dmaSample, false);
            channel_config_set_write_increment(&dmaSample, false);
            channel_config_set_dreq(&dmaSample, pio_get_dreq(pio1, Climate::smSample, false));
            channel_config_set_chain_to(&dmaSample, Climate::dmaChecksum);
            dma_channel_configure(Climate::dmaSample,
                                  &dmaSample,
                                  &Climate::checkFrame.rawPayload,
                                  &pio1->rxf[Climate::smSample],
                                  1U,
                                  false);
        }
        {
            dma_channel_config_t dmaChecksum{dma_channel_get_default_config(Climate::dmaChecksum)};
            channel_config_set_transfer_data_size(&dmaChecksum, dma_channel_transfer_size::DMA_SIZE_8);
            channel_config_set_read_increment(&dmaChecksum, true);
            channel_config_set_write_increment(&dmaChecksum, false);
            channel_config_set_ring(&dmaChecksum, false, 3U);
            channel_config_set_dreq(&dmaChecksum, pio_get_dreq(pio1, Climate::smCheck, true));
            channel_config_set_chain_to(&dmaChecksum, Climate::dmaSample);
            dma_channel_configure(Climate::dmaChecksum,
                                  &dmaChecksum,
                                  &pio1->txf[Climate::smCheck],
                                  &Climate::checkFrame,
                                  sizeof(Climate::CheckFrame),
                                  false);
        }
        dma_channel_start(Climate::dmaSample);
    }
    {
        {
            dma_channel_config_t dmaPop{dma_channel_get_default_config(Climate::dmaPop)};
            channel_config_set_transfer_data_size(&dmaPop, dma_channel_transfer_size::DMA_SIZE_32);
            channel_config_set_read_increment(&dmaPop, false);
            channel_config_set_write_increment(&dmaPop, false);
            channel_config_set_dreq(&dmaPop, pio_get_dreq(pio1, Climate::smCheck, false));
            channel_config_set_chain_to(&dmaPop, Climate::dmaCache);
            dma_channel_configure(Climate::dmaPop, &dmaPop, &Climate::discard, &pio1->rxf[Climate::smCheck], 1U, false);
        }
        {
            dma_channel_config_t dmaCache{dma_channel_get_default_config(Climate::dmaCache)};
            channel_config_set_transfer_data_size(&dmaCache, dma_channel_transfer_size::DMA_SIZE_32);
            channel_config_set_read_increment(&dmaCache, false);
            channel_config_set_write_increment(&dmaCache, false);
            channel_config_set_bswap(&dmaCache, true);
            channel_config_set_dreq(&dmaCache, pio_get_dreq(pio1, Climate::smCache, true));
            channel_config_set_chain_to(&dmaCache, Climate::dmaPop);
            dma_channel_configure(
                Climate::dmaCache, &dmaCache, &pio1->txf[Climate::smCache], &Climate::checkFrame.rawPayload, 1U, false);
        }
        dma_channel_start(Climate::dmaPop);
    }
    static_assert(Climate::smCache == 2U);
    irq_set_exclusive_handler(irq_num_rp2350::PIO1_IRQ_0, &onIrq);
    pio_set_irq0_source_enabled(pio1, pio_interrupt_source::pis_sm2_rx_fifo_not_empty, true);
    irq_set_enabled(irq_num_rp2350::PIO1_IRQ_0, true);
    pio_enable_sm_mask_in_sync(pio1, Climate::smMask);
}

void ClimateExtension::handle()
{
    if (tick)
    {
        tick = false;
        const uint32_t _payload{payload};
        const auto _temperature{static_cast<int16_t>(_payload)};
        humidity = static_cast<uint8_t>(_payload >> 16U);
        if constexpr (Kortlinje::device::temperature_unit == "°C")
        {
            temperature = static_cast<float>(_temperature) * .1F;
        }
        else if constexpr (Kortlinje::device::temperature_unit == "°F")
        {
            temperature = (static_cast<float>(_temperature) * .18F) + 32.F;
        }
        else
        {
            temperature = (static_cast<float>(_temperature) * .1F) + 273.15F;
        }
        HumidityMode::set(humidity);
        TemperatureMode::set(temperature);
        ConnectivityService::advertise(humidity, _temperature);
        transmit();
    }
}

void ClimateExtension::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_humidity")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::device_class].set("humidity");
        component[HomeAssistant::Abbreviations::name].set("Humidity");
        component[HomeAssistant::Abbreviations::platform].set("sensor");
        component[HomeAssistant::Abbreviations::state_class].set("measurement");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::unit_of_measurement].set("%");
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.humidity}}");
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_temperature")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::device_class].set("temperature");
        component[HomeAssistant::Abbreviations::name].set("Temperature");
        component[HomeAssistant::Abbreviations::platform].set("sensor");
        component[HomeAssistant::Abbreviations::state_class].set("measurement");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        if constexpr (Kortlinje::device::temperature_unit != "°F")
        {
            component[HomeAssistant::Abbreviations::suggested_display_precision].set(1U);
        }
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::unit_of_measurement].set(Kortlinje::device::temperature_unit);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.temperature}}");
    }
}

void __time_critical_func(ClimateExtension::onIrq)()
{
    while (!pio_sm_is_rx_fifo_empty(pio1, Climate::smCache))
    {
        payload = ~pio_sm_get(pio1, Climate::smCache);
        tick = true;
    }
}

void ClimateExtension::transmit()
{
    JsonDocument doc{};
    doc["humidity"].set(humidity);
    doc["temperature"].set(temperature);
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
