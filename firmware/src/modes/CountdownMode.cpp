#include "modes/CountdownMode.h"

#include "constants/HomeAssistant.h"
#include "extensions/AlarmExtension.h"
#include "extensions/MqttExtension.h"
#include "fonts/KortlinjeFont.h"
#include "handlers/TextHandler.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"
#include "services/ModesService.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#include <meta>
#include <string>
#include <string_view>

CountdownMode::~CountdownMode()
{
    if (beeping)
    {
        AlarmExtension::stop();
    }
}

/**
 * @brief Resets the countdown display state and blinking.
 */
void CountdownMode::begin() { transmit(); }

/**
 * @brief Updates the countdown display and handles completion blinking and beep.
 *
 * Redraws the remaining minutes and seconds when they change. When the
 * countdown reaches zero, triggers a 1-second solid piezo tone, begins blinking
 * the display, and publishes a completion event.
 */
void CountdownMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    const int64_t totalSeconds{static_cast<int64_t>(epoch.load(std::memory_order_acquire) - time(nullptr))};
    const int64_t clamped{std::clamp<int64_t>(totalSeconds, 0LL, (99LL * 60LL) + 59LL)};
    const uint8_t relMinutes{static_cast<uint8_t>(clamped / 60LL)};
    const uint8_t relSeconds{static_cast<uint8_t>(clamped % 60LL)};
    const bool expired{relMinutes == 0U && relSeconds == 0U && active.exchange(false, std::memory_order_acq_rel)};
    if (expired || relSeconds != seconds || relMinutes != minutes)
    {
        if (beeping)
        {
            beeping = false;
            AlarmExtension::stop();
        }
        minutes = relMinutes;
        seconds = relSeconds;
        blink = 0U;
        DisplayService::fillFrame(false);
        const KortlinjeFont font{};
        TextHandler(std::format("{:02d}:{:02d}", minutes, seconds), font).draw();
        if (expired && totalSeconds >= -3LL)
        {
            beeping = true;
            blink = 0xFEU;
            AlarmExtension::play(pattern);
            JsonDocument doc{};
            doc["event"].set("done");
            DeviceService::transmit(doc.as<JsonObjectConst>(), name, false);
        }
    }
    else if (blink != 0U)
    {
        --blink;
        if (beeping && blink <= 0xFCU)
        {
            beeping = false;
        }
        DisplayService::invertFrame();
    }
    if (totalSeconds > 0LL || blink != 0U)
    {
        startTimer();
    }
    else if (timerRunning)
    {
        ModesService::cancelTimer();
        timerRunning = false;
    }
}

/**
 * @brief Adds Home Assistant discovery components for countdown configuration.
 *
 * @param discovery Home Assistant discovery document to populate.
 * @param unique Unique identifier prefix for the discovered entities.
 */
void CountdownMode::onHomeAssistant(JsonDocument &discovery, std::string_view unique)
{
    constexpr std::string_view stateTopic{std::define_static_string(std::string{MqttExtension::topicPrefix} + name)};
    constexpr std::string_view id{std::define_static_string(std::string{name} + "_timestamp")};
    JsonObject component{discovery[HomeAssistant::Abbreviations::components][id].to<JsonObject>()};
    component[HomeAssistant::Abbreviations::command_template].set(R"({"timestamp":"{{value}}"})");
    component[HomeAssistant::Abbreviations::command_topic].set(
        std::define_static_string(std::string{stateTopic} + "/set"));
    component[HomeAssistant::Abbreviations::entity_category].set("config");
    component[HomeAssistant::Abbreviations::icon].set("mdi:timer-sand-full");
    component[HomeAssistant::Abbreviations::name].set(name);
    component[HomeAssistant::Abbreviations::platform].set("time");
    component[HomeAssistant::Abbreviations::state_topic].set(stateTopic);
    component[HomeAssistant::Abbreviations::unique_id].set(std::string{unique} + id);
    component[HomeAssistant::Abbreviations::value_template].set("{{value_json.timestamp}}");
}

/**
 * @brief Updates the countdown target time from a received payload.
 *
 * @param payload Payload containing a duration in seconds or a local clock timestamp (HH:MM or HH:MM:SS).
 * @param source Origin of the payload.
 */
void CountdownMode::onReceive(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(source);
    if (payload["time"].is<uint32_t>())
    {
        epoch.store(time(nullptr) + static_cast<time_t>(payload["time"].as<uint32_t>()), std::memory_order_release);
        active.store(true, std::memory_order_release);
        tick = true;
        transmit();
    }
    else if (payload["timestamp"].is<std::string_view>())
    {
        const std::string_view value{payload["timestamp"].as<std::string_view>()};
        const char *const end{value.data() + value.size()};
        int hour{0};
        int minute{0};
        int second{0};
        const auto [hourEnd, hourErr]{std::from_chars(value.data(), end, hour)};
        if (hourErr != std::errc{} || hourEnd == end || *hourEnd != ':' || hour < 0 || hour >= 24)
        {
            return;
        }
        const auto [minEnd, minErr]{std::from_chars(hourEnd + 1, end, minute)};
        if (minErr != std::errc{} || minute < 0 || minute >= 60)
        {
            return;
        }
        if (minEnd != end)
        {
            if (*minEnd != ':')
            {
                return;
            }
            const auto [secEnd, secErr]{std::from_chars(minEnd + 1, end, second)};
            if (secErr != std::errc{} || secEnd != end || second < 0 || second >= 60)
            {
                return;
            }
        }
        const time_t now{time(nullptr)};
        tm local{};
        if (localtime_r(&now, &local) != nullptr)
        {
            local.tm_hour = hour;
            local.tm_min = minute;
            local.tm_sec = second;
            local.tm_isdst = -1;
            time_t target{mktime(&local)};
            if (target <= now)
            {
                ++local.tm_mday;
                local.tm_isdst = -1;
                target = mktime(&local);
            }
            epoch.store(target, std::memory_order_release);
            active.store(true, std::memory_order_release);
            tick = true;
            transmit();
        }
    }
}

void CountdownMode::startTimer()
{
    if (!timerRunning)
    {
        timerRunning = ModesService::addTimer(-1'000'000LL, &onTimer);
    }
}

/**
 * @brief Publishes the current countdown target clock timestamp.
 *
 * The timestamp is formatted as local time (HH:MM:SS).
 */
void CountdownMode::transmit()
{
    const time_t timer{std::max(epoch.load(std::memory_order_acquire), time(nullptr))};
    tm local{};
    if (localtime_r(&timer, &local) != nullptr)
    {
        std::array<char, 8U> buffer{};
        const auto [end, _]{std::format_to_n(
            buffer.data(), buffer.size(), "{:02d}:{:02d}:{:02d}", local.tm_hour, local.tm_min, local.tm_sec)};
        JsonDocument doc{};
        doc["timestamp"].set(std::string_view(buffer.data(), static_cast<size_t>(end - buffer.data())));
        DeviceService::transmit(doc.as<JsonObjectConst>(), name);
    }
}

bool __time_critical_func(CountdownMode::onTimer)(repeating_timer *rt)
{
    static_cast<CountdownMode *>(rt->user_data)->tick = true;
    return true;
}
