#include "extensions/AlarmExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/secrets.h"
#include "extensions/MqttExtension.h"
#include "handlers/ConfigHandler.h"
#include "pio/alarm.pio.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <ctime>
#include <format>
#include <hardware/dma.h>
#include <hardware/gpio.h>
#include <hardware/pio.h>
#include <hardware/sync.h>
#include <meta>
#include <string>
#include <sys/time.h>

namespace Alarm
{
constexpr uint dmaCtrl{3U};
constexpr uint dmaData{dmaCtrl + 1U};
constexpr uint offset{PIO_INSTRUCTION_COUNT - alarm_program.length};
constexpr uint sm3{3U};
constexpr uint32_t dmaMask{(0b1U << dmaCtrl) | (0b1U << dmaData)};
} // namespace Alarm

const std::array<uint32_t, 8U> AlarmExtension::patternAlarm1{
    tone(0b1U << 12U, 0b1U << 16U),
    restUs(0b1U << 16U),
    tone(0b1U << 12U, 0b1U << 16U),
    restUs(0b1U << 16U),
    tone(0b1U << 12U, 0b1U << 16U),
    restUs(0b1U << 16U),
    tone(0b1U << 12U, 0b1U << 16U),
    restUs(0b1U << 20U),
};

const std::array<uint32_t, 8U> AlarmExtension::patternAlarm2{
    tone(0b1U << 11U, 0b1U << 16U),
    restUs(0b1U << 16U),
    tone(0b1U << 11U, 0b1U << 16U),
    restUs(0b1U << 16U),
    tone(0b1U << 11U, 0b1U << 16U),
    restUs(0b1U << 16U),
    tone(0b1U << 11U, 0b1U << 16U),
    restUs(0b1U << 20U),
};

const std::array<uint32_t, 8U> AlarmExtension::patternSnooze{
    tone(0b1U << 12U, 0b1U << 16U),
    restUs(0b1U << 16U),
    tone(0b1U << 11U, 0b1U << 16U),
    restUs(0b1U << 16U),
    tone(0b1U << 12U, 0b1U << 16U),
    restUs(0b1U << 16U),
    tone(0b1U << 11U, 0b1U << 16U),
    restUs(0b1U << 19),
};

AlarmExtension::AlarmTime AlarmExtension::alarm1{
    .symbol = DisplayService::Symbol::ALARM1,
    .pattern = patternAlarm1,
};

AlarmExtension::AlarmTime AlarmExtension::alarm2{
    .symbol = DisplayService::Symbol::ALARM2,
    .pattern = patternAlarm2,
};

void AlarmExtension::configure()
{
    static_assert(cycleBits == alarm_CYCLE_BITS);
    static_assert(halfBits == alarm_HALF_BITS);
    static_assert(halfOverhead == alarm_HALF_OVERHEAD);
    pio_add_program_at_offset(pio0, &alarm_program, Alarm::offset);
    pio_sm_claim(pio0, Alarm::sm3);
    dma_claim_mask(Alarm::dmaMask);
}

void AlarmExtension::begin()
{
    pio_sm_config config{alarm_program_get_default_config(Alarm::offset)};
    sm_config_set_sideset_pin_base(&config, Kortlinje::pin::audio_buzzer);
    sm_config_set_out_pin_base(&config, Kortlinje::pin::audio_buzzer);
    gpio_set_drive_strength(Kortlinje::pin::audio_buzzer, gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
    gpio_set_pulls(Kortlinje::pin::audio_buzzer, false, false);
    pio_sm_init(pio0, Alarm::sm3, Alarm::offset, &config);
    pio_sm_set_pins_with_mask(pio0, Alarm::sm3, 0U, 0b1U << Kortlinje::pin::audio_buzzer);
    pio_sm_set_consecutive_pindirs(pio0, Alarm::sm3, Kortlinje::pin::audio_buzzer, 1U, true);
    pio_gpio_init(pio0, Kortlinje::pin::audio_buzzer);
    std::array<uint8_t, 3U> data{};
    if (ConfigHandler::get(name, "alarms", data))
    {
        const uint32_t blob{static_cast<uint32_t>(data[0U]) | (static_cast<uint32_t>(data[1U]) << 8U) |
                            (static_cast<uint32_t>(data[2U]) << 16U)};
        const uint8_t hour1{static_cast<uint8_t>((blob >> 6U) & 0x1FU)};
        const uint8_t minute1{static_cast<uint8_t>(blob & 0x3FU)};
        if (hour1 < 24U && minute1 < 60U)
        {
            alarm1.hour = hour1;
            alarm1.minute = minute1;
            alarm1.armed = ((blob >> 11U) & 0x1U) != 0U;
        }
        const uint8_t hour2{static_cast<uint8_t>((blob >> 18U) & 0x1FU)};
        const uint8_t minute2{static_cast<uint8_t>((blob >> 12U) & 0x3FU)};
        if (hour2 < 24U && minute2 < 60U)
        {
            alarm2.hour = hour2;
            alarm2.minute = minute2;
            alarm2.armed = ((blob >> 23U) & 0x1U) != 0U;
        }
        for (AlarmTime *alarm : {&alarm1, &alarm2})
        {
            if (alarm->armed)
            {
                schedule(*alarm);
                DisplayService::setPixel(alarm->symbol, true);
            }
        }
    }
}

void AlarmExtension::handle()
{
    if (activeExpired)
    {
        activeExpired = false;
        if (state == State::RINGING)
        {
            activeAlarm = nullptr;
            state = State::IDLE;
            stopAudio();
        }
        else if (state == State::SNOOZED)
        {
            ring(patternSnooze, activeAlarm);
        }
    }
    for (AlarmTime *alarm : {&alarm1, &alarm2})
    {
        if (alarm->triggered)
        {
            alarm->triggered = false;
            schedule(*alarm, true);
            if (alarm->armed)
            {
                ring(alarm->pattern, alarm);
            }
        }
    }
    if (customDirty.load(std::memory_order_acquire))
    {
        std::array<uint32_t, audioBufferSize> localBuffer{};
        size_t length{0U};
        bool loop{false};
        {
            const uint32_t irqStatus{save_and_disable_interrupts()};
            while (customLock.test_and_set(std::memory_order_acquire))
            {
                tight_loop_contents();
            }
            length = customLength;
            loop = customLoop;
            std::copy_n(customBuffer.begin(), length, localBuffer.begin());
            customDirty.store(false, std::memory_order_relaxed);
            customLock.clear(std::memory_order_release);
            restore_interrupts(irqStatus);
        }
        if (state != State::RINGING)
        {
            if (length != 0U)
            {
                playingCustom = true;
                startAudio({localBuffer.data(), length}, loop);
            }
            else if (playingCustom)
            {
                playingCustom = false;
                stopAudio();
            }
        }
    }
    if (dirty)
    {
        dirty = false;
        save();
    }
    if (pending)
    {
        pending = false;
        transmit();
    }
}

void AlarmExtension::cancel(volatile alarm_id_t &id)
{
    if (const alarm_id_t _id{id}; _id > 0)
    {
        id = 0;
        cancel_alarm(_id);
    }
}

void AlarmExtension::clearCustom()
{
    const uint32_t irqStatus{save_and_disable_interrupts()};
    while (customLock.test_and_set(std::memory_order_acquire))
    {
        tight_loop_contents();
    }
    customLength = 0U;
    customLoop = false;
    customDirty.store(false, std::memory_order_relaxed);
    customLock.clear(std::memory_order_release);
    restore_interrupts(irqStatus);
    playingCustom = false;
}

void AlarmExtension::dismiss()
{
    cancel(activeId);
    activeExpired = false;
    activeAlarm = nullptr;
    state = State::IDLE;
    clearCustom();
    stopAudio();
    DisplayService::setPixel(DisplayService::Symbol::SNOOZE, false);
}

time_t AlarmExtension::getEpoch(time_t now, const AlarmTime &config)
{
    tm timeInfo{};
    if (localtime_r(&now, &timeInfo) == nullptr)
    {
        return 0;
    }
    timeInfo.tm_hour = static_cast<int>(config.hour);
    timeInfo.tm_min = static_cast<int>(config.minute);
    timeInfo.tm_sec = 0;
    timeInfo.tm_isdst = -1;
    time_t target{mktime(&timeInfo)};
    if (target <= now)
    {
        ++timeInfo.tm_mday;
        timeInfo.tm_isdst = -1;
        target = mktime(&timeInfo);
    }
    return target;
}

bool AlarmExtension::isArmed1() { return alarm1.armed; }

bool AlarmExtension::isArmed2() { return alarm2.armed; }

int64_t __time_critical_func(AlarmExtension::onActive)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    static_cast<void>(user_data);
    activeId = 0;
    activeExpired = true;
    return 0LL;
}

void AlarmExtension::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    constexpr std::string_view commandTopic{std::define_static_string(std::string{stateTopic} + "/set")};
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_arm1")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::command_template].set(R"({"alarm1":{"armed":{{value}}}})");
        component[HomeAssistant::Abbreviations::command_topic].set(commandTopic);
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::icon].set("mdi:alarm");
        component[HomeAssistant::Abbreviations::name].set("Alarm 1");
        component[HomeAssistant::Abbreviations::payload_off].set("false");
        component[HomeAssistant::Abbreviations::payload_on].set("true");
        component[HomeAssistant::Abbreviations::platform].set("switch");
        component[HomeAssistant::Abbreviations::state_off].set("False");
        component[HomeAssistant::Abbreviations::state_on].set("True");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.alarm1.armed}}");
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_arm2")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::command_template].set(R"({"alarm2":{"armed":{{value}}}})");
        component[HomeAssistant::Abbreviations::command_topic].set(commandTopic);
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::icon].set("mdi:alarm");
        component[HomeAssistant::Abbreviations::name].set("Alarm 2");
        component[HomeAssistant::Abbreviations::payload_off].set("false");
        component[HomeAssistant::Abbreviations::payload_on].set("true");
        component[HomeAssistant::Abbreviations::platform].set("switch");
        component[HomeAssistant::Abbreviations::state_off].set("False");
        component[HomeAssistant::Abbreviations::state_on].set("True");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.alarm2.armed}}");
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_dismiss")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::command_topic].set(commandTopic);
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::icon].set("mdi:alarm-off");
        component[HomeAssistant::Abbreviations::name].set("Dismiss");
        component[HomeAssistant::Abbreviations::payload_press].set(R"({"action":"dismiss"})");
        component[HomeAssistant::Abbreviations::platform].set("button");
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_snooze")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::command_topic].set(commandTopic);
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::icon].set("mdi:alarm-snooze");
        component[HomeAssistant::Abbreviations::name].set("Snooze");
        component[HomeAssistant::Abbreviations::payload_press].set(R"({"action":"snooze"})");
        component[HomeAssistant::Abbreviations::platform].set("button");
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_time1")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::command_template].set(R"({"alarm1":{"time":"{{value}}"}})");
        component[HomeAssistant::Abbreviations::command_topic].set(commandTopic);
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::entity_category].set("config");
        component[HomeAssistant::Abbreviations::icon].set("mdi:alarm");
        component[HomeAssistant::Abbreviations::name].set("Alarm 1");
        component[HomeAssistant::Abbreviations::platform].set("time");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.alarm1.time}}");
    }
    {
        constexpr std::string_view id{std::define_static_string(std::string{name} + "_time2")};
        JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
        component[HomeAssistant::Abbreviations::command_template].set(R"({"alarm2":{"time":"{{value}}"}})");
        component[HomeAssistant::Abbreviations::command_topic].set(commandTopic);
        component[HomeAssistant::Abbreviations::enabled_by_default].set(false);
        component[HomeAssistant::Abbreviations::entity_category].set("config");
        component[HomeAssistant::Abbreviations::icon].set("mdi:alarm");
        component[HomeAssistant::Abbreviations::name].set("Alarm 2");
        component[HomeAssistant::Abbreviations::platform].set("time");
        component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
        component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
        component[HomeAssistant::Abbreviations::value_template].set("{{value_json.alarm2.time}}");
    }
}

void AlarmExtension::onReceive(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(source);
    if (payload["action"].is<std::string_view>())
    {
        const std::string_view action{payload["action"].as<std::string_view>()};
        if (action == "dismiss")
        {
            dismiss();
        }
        else if (action == "snooze")
        {
            snooze();
        }
    }
    if (const auto parsed{payload["alarm1"]["time"].is<std::string_view>()
                              ? parseTime(payload["alarm1"]["time"].as<std::string_view>())
                              : std::nullopt})
    {
        setTime1(parsed->first, parsed->second);
    }
    if (const auto parsed{payload["alarm2"]["time"].is<std::string_view>()
                              ? parseTime(payload["alarm2"]["time"].as<std::string_view>())
                              : std::nullopt})
    {
        setTime2(parsed->first, parsed->second);
    }
    if (payload["alarm1"]["armed"].is<bool>())
    {
        setArming1(payload["alarm1"]["armed"].as<bool>());
    }
    if (payload["alarm2"]["armed"].is<bool>())
    {
        setArming2(payload["alarm2"]["armed"].as<bool>());
    }
}

int64_t __time_critical_func(AlarmExtension::onSchedule)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    AlarmTime &alarm{*static_cast<AlarmTime *>(user_data)};
    alarm.id = 0;
    alarm.triggered = true;
    return 0LL;
}

std::optional<std::pair<uint8_t, uint8_t>> AlarmExtension::parseTime(std::string_view value)
{
    const char *const end{value.data() + value.size()};
    uint8_t hour{0U};
    uint8_t minute{0U};
    const auto [hourEnd, hourError]{std::from_chars(value.data(), end, hour)};
    if (hourError != std::errc{} || hourEnd == end || *hourEnd != ':' || hour >= 24U)
    {
        return std::nullopt;
    }
    const auto [minuteEnd, minuteError]{std::from_chars(hourEnd + 1, end, minute)};
    if (minuteError != std::errc{} || minute >= 60U)
    {
        return std::nullopt;
    }
    if (minuteEnd != end)
    {
        uint8_t second{0U};
        if (*minuteEnd != ':')
        {
            return std::nullopt;
        }
        const auto [secondEnd, secondError]{std::from_chars(minuteEnd + 1, end, second)};
        if (secondError != std::errc{} || secondEnd != end || second >= 60U)
        {
            return std::nullopt;
        }
    }
    return std::pair{hour, minute};
}

void AlarmExtension::play(std::span<const uint32_t> pattern, bool loop)
{
    const size_t count{std::min(pattern.size(), customBuffer.size())};
    const uint32_t irqStatus{save_and_disable_interrupts()};
    while (customLock.test_and_set(std::memory_order_acquire))
    {
        tight_loop_contents();
    }
    std::copy_n(pattern.begin(), count, customBuffer.begin());
    customLength = count;
    customLoop = loop;
    customDirty.store(true, std::memory_order_release);
    customLock.clear(std::memory_order_release);
    restore_interrupts(irqStatus);
}

void AlarmExtension::reschedule()
{
    schedule(alarm1);
    schedule(alarm2);
}

void AlarmExtension::ring(std::span<const uint32_t> pattern, const AlarmTime *source)
{
    cancel(activeId);
    activeExpired = false;
    activeAlarm = source;
    state = State::RINGING;
    clearCustom();
    DisplayService::setPixel(DisplayService::Symbol::SNOOZE, false);
    DisplayService::setPower(true);
    startAudio(pattern, true);
    const alarm_id_t _id{add_alarm_in_us(ringDurationUs, &onActive, nullptr, true)};
    if (!activeExpired && _id > 0)
    {
        activeId = _id;
    }
}

void AlarmExtension::save()
{
    const uint32_t alarm1Time{static_cast<uint32_t>(alarm1.minute & 0x3FU) |
                              (static_cast<uint32_t>(alarm1.hour & 0x1FU) << 6U)};
    const uint32_t alarm2Time{(static_cast<uint32_t>(alarm2.minute & 0x3FU) << 12U) |
                              (static_cast<uint32_t>(alarm2.hour & 0x1FU) << 18U)};
    const uint32_t armedBits{(alarm1.armed ? (0b1U << 11U) : 0U) | (alarm2.armed ? (0b1U << 23U) : 0U)};
    const uint32_t blob{alarm1Time | alarm2Time | armedBits};
    const std::array<uint8_t, 3U> data{
        static_cast<uint8_t>(blob & 0xFFU),
        static_cast<uint8_t>((blob >> 8U) & 0xFFU),
        static_cast<uint8_t>((blob >> 16U) & 0xFFU),
    };
    ConfigHandler::set(name, "alarms", data);
}

void AlarmExtension::schedule(AlarmTime &alarm, bool nextDay)
{
    cancel(alarm.id);
    alarm.triggered = false;
    timeval now{};
    if (!alarm.armed || gettimeofday(&now, nullptr) != 0 || now.tv_sec < minEpoch)
    {
        return;
    }
    const time_t epoch{getEpoch(nextDay ? (now.tv_sec + 2) : now.tv_sec, alarm)};
    if (epoch > now.tv_sec)
    {
        const uint64_t deltaUs{static_cast<uint64_t>(epoch - now.tv_sec) * 1'000'000ULL};
        const uint64_t delayUs{deltaUs - static_cast<uint64_t>(now.tv_usec)};
        const alarm_id_t _id{add_alarm_in_us(std::max<uint64_t>(1ULL, delayUs), &onSchedule, &alarm, true)};
        if (!alarm.triggered && _id > 0)
        {
            alarm.id = _id;
        }
    }
}

void AlarmExtension::setArming(AlarmTime &alarm, bool arm)
{
    if (alarm.armed == arm)
    {
        return;
    }
    alarm.armed = arm;
    if (!arm && activeAlarm == &alarm)
    {
        dismiss();
    }
    schedule(alarm);
    DisplayService::setPixel(alarm.symbol, arm);
    dirty = true;
    pending = true;
}

void AlarmExtension::setArming1(bool arm) { setArming(alarm1, arm); }

void AlarmExtension::setArming2(bool arm) { setArming(alarm2, arm); }

void AlarmExtension::setTime(AlarmTime &alarm, uint8_t hour, uint8_t minute)
{
    if (hour >= 24U || minute >= 60U || (alarm.hour == hour && alarm.minute == minute))
    {
        return;
    }
    alarm.hour = hour;
    alarm.minute = minute;
    if (alarm.armed)
    {
        schedule(alarm);
    }
    dirty = true;
    pending = true;
}

void AlarmExtension::setTime1(uint8_t hour, uint8_t minute) { setTime(alarm1, hour, minute); }

void AlarmExtension::setTime2(uint8_t hour, uint8_t minute) { setTime(alarm2, hour, minute); }

void AlarmExtension::snooze()
{
    if (state != State::RINGING)
    {
        return;
    }
    cancel(activeId);
    activeExpired = false;
    state = State::SNOOZED;
    stopAudio();
    const alarm_id_t _id{add_alarm_in_us(snoozeDurationUs, &onActive, nullptr, true)};
    if (!activeExpired && _id > 0)
    {
        activeId = _id;
    }
    DisplayService::setPixel(DisplayService::Symbol::SNOOZE, true);
}

void AlarmExtension::startAudio(std::span<const uint32_t> pattern, bool loop)
{
    stopAudio();
    const size_t count{std::min(pattern.size(), audioBuffer.size())};
    if (count == 0U)
    {
        return;
    }
    std::copy_n(pattern.begin(), count, audioBuffer.begin());
    if (loop)
    {
        dma_channel_config_t ctrlConfig{dma_channel_get_default_config(Alarm::dmaCtrl)};
        channel_config_set_transfer_data_size(&ctrlConfig, dma_channel_transfer_size::DMA_SIZE_32);
        channel_config_set_read_increment(&ctrlConfig, false);
        channel_config_set_write_increment(&ctrlConfig, false);
        dma_channel_configure(
            Alarm::dmaCtrl, &ctrlConfig, &dma_hw->ch[Alarm::dmaData].al3_read_addr_trig, &reloadAddr, 1U, false);
    }
    dma_channel_config_t dataConfig{dma_channel_get_default_config(Alarm::dmaData)};
    channel_config_set_transfer_data_size(&dataConfig, dma_channel_transfer_size::DMA_SIZE_32);
    channel_config_set_read_increment(&dataConfig, true);
    channel_config_set_write_increment(&dataConfig, false);
    channel_config_set_dreq(&dataConfig, pio_get_dreq(pio0, Alarm::sm3, true));
    channel_config_set_chain_to(&dataConfig, loop ? Alarm::dmaCtrl : Alarm::dmaData);
    __dmb();
    dma_channel_configure(
        Alarm::dmaData, &dataConfig, &pio0->txf[Alarm::sm3], audioBuffer.data(), static_cast<uint>(count), true);
    pio_sm_set_enabled(pio0, Alarm::sm3, true);
}

void AlarmExtension::stop()
{
    const uint32_t irqStatus{save_and_disable_interrupts()};
    while (customLock.test_and_set(std::memory_order_acquire))
    {
        tight_loop_contents();
    }
    customLength = 0U;
    customLoop = false;
    customDirty.store(true, std::memory_order_release);
    customLock.clear(std::memory_order_release);
    restore_interrupts(irqStatus);
}

void AlarmExtension::stopAudio()
{
    pio_sm_set_enabled(pio0, Alarm::sm3, false);
    hw_clear_bits(&dma_hw->ch[Alarm::dmaData].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    hw_clear_bits(&dma_hw->ch[Alarm::dmaCtrl].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    dma_channel_abort(Alarm::dmaData);
    dma_channel_abort(Alarm::dmaCtrl);
    dma_hw->intr = Alarm::dmaMask;
    pio_sm_clear_fifos(pio0, Alarm::sm3);
    pio_sm_restart(pio0, Alarm::sm3);
    pio_sm_clkdiv_restart(pio0, Alarm::sm3);
    pio_sm_exec(pio0, Alarm::sm3, pio_encode_jmp(Alarm::offset));
    pio_sm_exec(pio0, Alarm::sm3, pio_encode_mov(pio_src_dest::pio_pins, pio_src_dest::pio_null));
}

void AlarmExtension::transmit()
{
    JsonDocument doc{};
    doc["alarm1"]["armed"].set(alarm1.armed);
    doc["alarm1"]["time"].set(std::format("{:02d}:{:02d}", alarm1.hour, alarm1.minute));
    doc["alarm2"]["armed"].set(alarm2.armed);
    doc["alarm2"]["time"].set(std::format("{:02d}:{:02d}", alarm2.hour, alarm2.minute));
    DeviceService::transmit(doc.as<JsonObjectConst>(), name);
}
