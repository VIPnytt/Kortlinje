#include "extensions/AlarmExtension.h"

#include "constants/HomeAssistant.h"
#include "constants/Kortlinje.h"
#include "extensions/MqttExtension.h"
#include "handlers/ConfigHandler.h"
#include "pio/alarm.pio.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <algorithm>
#include <charconv>
#include <hardware/sync.h>
#include <string>
#include <time.h>

namespace Alarm
{
constexpr uint offset{PIO_INSTRUCTION_COUNT - alarm_program.length};
constexpr uint sm1{1U};
} // namespace Alarm

void AlarmExtension::configure()
{
    pio_add_program_at_offset(pio2, &alarm_program, Alarm::offset);
    pio_sm_claim(pio2, Alarm::sm1);
}

void AlarmExtension::begin()
{
    pio_sm_config config{alarm_program_get_default_config(Alarm::offset)};
    sm_config_set_sideset_pins(&config, Kortlinje::pin::audio_buzzer);
    sm_config_set_out_pins(&config, Kortlinje::pin::audio_buzzer, 1U);
    sm_config_set_out_shift(&config, true, false, 16U);
    sm_config_set_clkdiv_int_frac8(&config, static_cast<uint32_t>(F_CPU) / (0b1UL << 13U), 0U);
    pio_gpio_init(pio2, Kortlinje::pin::audio_buzzer);
    gpio_disable_pulls(Kortlinje::pin::audio_buzzer);
    gpio_set_drive_strength(Kortlinje::pin::audio_buzzer, gpio_drive_strength::GPIO_DRIVE_STRENGTH_2MA);
    pio_sm_set_consecutive_pindirs(pio2, Alarm::sm1, Kortlinje::pin::audio_buzzer, 1U, true);
    pio_sm_init(pio2, Alarm::sm1, Alarm::offset, &config);
    pio_sm_put_blocking(pio2, Alarm::sm1, (0b1UL << 8U) - 1U);
    pio_sm_exec(pio2, Alarm::sm1, pio_encode_pull(false, false));
    pio_sm_exec(pio2, Alarm::sm1, pio_encode_mov(pio_src_dest::pio_isr, pio_src_dest::pio_osr));
    pio_sm_exec(pio2, Alarm::sm1, pio_encode_set(pio_src_dest::pio_y, 0b1010101U));
    pio_sm_exec(pio2, Alarm::sm1, pio_encode_mov(pio_src_dest::pio_pins, pio_src_dest::pio_null));
    std::array<uint8_t, 3U> data{};
    if (ConfigHandler::get(name, "alarms", data))
    {
        const uint32_t blob{static_cast<uint32_t>(data[0U]) | (static_cast<uint32_t>(data[1U]) << 8U) |
                            (static_cast<uint32_t>(data[2U]) << 16U)};
        alarm1.hour = static_cast<uint8_t>((blob >> 6U) & 0x1FU);
        alarm2.hour = static_cast<uint8_t>((blob >> 18U) & 0x1FU);
        alarm1.minute = static_cast<uint8_t>(blob & 0x3FU);
        alarm2.minute = static_cast<uint8_t>((blob >> 12U) & 0x3FU);
        alarm1.armed = ((blob >> 11U) & 0x1U) != 0U;
        alarm2.armed = ((blob >> 23U) & 0x1U) != 0U;
        if (alarm1.armed || alarm2.armed)
        {
            reschedule();
            DisplayService::setPixel(DisplayService::Symbol::ALARM1, alarm1.armed);
            DisplayService::setPixel(DisplayService::Symbol::ALARM2, alarm2.armed);
        }
    }
}

void AlarmExtension::handle()
{
    if (pending)
    {
        pending = false;
        transmit();
    }
    else if (timeout)
    {
        timeout = false;
        dismiss();
    }
    if (const bool requested{beepRequested}; requested != lastBeepRequested)
    {
        lastBeepRequested = requested;
        const uint32_t irqStatus{save_and_disable_interrupts()};
        if (requested)
        {
            if (state != State::RINGING && !beeping)
            {
                beeping = true;
                pio_sm_clkdiv_restart(pio2, Alarm::sm1);
                pio_sm_exec(pio2, Alarm::sm1, pio_encode_jmp(Alarm::offset));
                pio_sm_set_enabled(pio2, Alarm::sm1, true);
            }
        }
        else if (beeping && state != State::RINGING)
        {
            beeping = false;
            pio_sm_set_enabled(pio2, Alarm::sm1, false);
            pio_sm_exec(pio2, Alarm::sm1, pio_encode_mov(pio_src_dest::pio_pins, pio_src_dest::pio_null));
        }
        restore_interrupts(irqStatus);
    }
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

void AlarmExtension::save()
{
    const uint32_t blob{
        static_cast<uint32_t>(alarm1.minute & 0x3FUL) | (static_cast<uint32_t>(alarm1.hour & 0x1FUL) << 6U) |
        static_cast<uint32_t>(alarm1.armed ? 0b1UL << 11U : 0UL) |
        (static_cast<uint32_t>(alarm2.minute & 0x3FUL) << 12U) | (static_cast<uint32_t>(alarm2.hour & 0x1FUL) << 18U) |
        static_cast<uint32_t>(alarm2.armed ? 0b1UL << 23U : 0U)};
    const std::array<uint8_t, 3U> data{static_cast<uint8_t>(blob & 0xFFUL),
                                       static_cast<uint8_t>((blob >> 8U) & 0xFFUL),
                                       static_cast<uint8_t>((blob >> 16U) & 0xFFUL)};
    ConfigHandler::set(name, "alarms", data);
}

void AlarmExtension::cancelTimer()
{
    const alarm_id_t _alarmId{alarmId};
    if (_alarmId > 0L)
    {
        alarmId = 0L;
        cancel_alarm(_alarmId);
    }
}

void AlarmExtension::dismiss()
{
    cancelTimer();
    beeping = false;
    pio_sm_set_enabled(pio2, Alarm::sm1, false);
    pio_sm_exec(pio2, Alarm::sm1, pio_encode_mov(pio_src_dest::pio_pins, pio_src_dest::pio_null));
    state = State::IDLE;
    reschedule();
    DisplayService::setPixel(DisplayService::Symbol::SNOOZE, false);
}

time_t AlarmExtension::getEpoch(time_t now, AlarmTime config)
{
    struct tm timeInfo{};
    localtime_r(&now, &timeInfo);
    timeInfo.tm_hour = static_cast<int>(config.hour);
    timeInfo.tm_min = static_cast<int>(config.minute);
    timeInfo.tm_sec = 0;
    timeInfo.tm_isdst = -1;
    time_t target{mktime(&timeInfo)};
    if (target <= now)
    {
        timeInfo.tm_mday += 1;
        timeInfo.tm_isdst = -1;
        target = mktime(&timeInfo);
    }
    return target;
}

bool AlarmExtension::isArmed1() { return alarm1.armed; }

bool AlarmExtension::isArmed2() { return alarm2.armed; }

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

int64_t __time_critical_func(AlarmExtension::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    static_cast<void>(user_data);
    alarmId = 0L;
    if (state == State::RINGING)
    {
        pio_sm_set_enabled(pio2, Alarm::sm1, false);
        pio_sm_exec(pio2, Alarm::sm1, pio_encode_mov(pio_src_dest::pio_pins, pio_src_dest::pio_null));
        timeout = true;
    }
    else
    {
        state = State::RINGING;
        if (!beeping)
        {
            pio_sm_clkdiv_restart(pio2, Alarm::sm1);
            pio_sm_exec(pio2, Alarm::sm1, pio_encode_jmp(Alarm::offset));
            pio_sm_set_enabled(pio2, Alarm::sm1, true);
        }
        beeping = false;
        DisplayService::setPixel(DisplayService::Symbol::SNOOZE, false);
        DisplayService::setPower(true);
        alarmId = add_alarm_in_us(0b1ULL << 30U, &onAlarm, nullptr, true);
    }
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
    if (minuteError != std::errc{} || minute >= 60U || (minuteEnd != end && *minuteEnd != ':'))
    {
        return std::nullopt;
    }
    return std::pair{hour, minute};
}

void AlarmExtension::reschedule()
{
    if (state != State::IDLE)
    {
        return;
    }
    cancelTimer();
    if (!alarm1.armed && !alarm2.armed)
    {
        return;
    }
    const time_t now{time(nullptr)};
    const time_t _epoch1{alarm1.armed ? getEpoch(now, alarm1) : 0LL};
    const time_t _epoch2{alarm2.armed ? getEpoch(now, alarm2) : 0LL};
    time_t epoch{0LL};
    if (_epoch1 > 0LL && _epoch2 > 0LL)
    {
        epoch = min(_epoch1, _epoch2);
    }
    else if (_epoch1 > 0LL)
    {
        epoch = _epoch1;
    }
    else if (_epoch2 > 0LL)
    {
        epoch = _epoch2;
    }
    if (epoch > now)
    {
        alarmId = add_alarm_in_us(static_cast<uint64_t>(epoch - now) * 1'000'000ULL, &onAlarm, nullptr, true);
    }
}

void AlarmExtension::setArming1(bool arm)
{
    if (alarm1.armed == arm)
    {
        return;
    }
    alarm1.armed = arm;
    reschedule();
    DisplayService::setPixel(DisplayService::Symbol::ALARM1, alarm1.armed);
    save();
    pending = true;
}

void AlarmExtension::setArming2(bool arm)
{
    if (alarm2.armed == arm)
    {
        return;
    }
    alarm2.armed = arm;
    reschedule();
    DisplayService::setPixel(DisplayService::Symbol::ALARM2, alarm2.armed);
    save();
    pending = true;
}

void AlarmExtension::setBeep(bool enable) { beepRequested = enable; }

void AlarmExtension::setTime1(uint8_t hour, uint8_t minute)
{
    if (alarm1.hour == hour && alarm1.minute == minute)
    {
        return;
    }
    alarm1.hour = hour;
    alarm1.minute = minute;
    reschedule();
    save();
    pending = true;
}

void AlarmExtension::setTime2(uint8_t hour, uint8_t minute)
{
    if (alarm2.hour == hour && alarm2.minute == minute)
    {
        return;
    }
    alarm2.hour = hour;
    alarm2.minute = minute;
    reschedule();
    save();
    pending = true;
}

void AlarmExtension::snooze()
{
    if (state != State::RINGING)
    {
        return;
    }
    cancelTimer();
    pio_sm_set_enabled(pio2, Alarm::sm1, false);
    pio_sm_exec(pio2, Alarm::sm1, pio_encode_mov(pio_src_dest::pio_pins, pio_src_dest::pio_null));
    alarmId = add_alarm_in_us(0b1ULL << 29U, &onAlarm, nullptr, true);
    state = State::SNOOZED;
    DisplayService::setPixel(DisplayService::Symbol::SNOOZE, true);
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
