#include "modes/CountdownMode.h"

#include "constants/HomeAssistant.h"
#include "extensions/AlarmExtension.h"
#include "extensions/MqttExtension.h"
#include "fonts/KortlinjeFont.h"
#include "handlers/TextHandler.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <algorithm>
#include <array>
#include <format>
#include <iomanip>
#include <meta>
#include <sstream>
#include <string>
#include <string_view>
#include <time.h>

CountdownMode::~CountdownMode()
{
    stopTimer();
    if (beeping)
    {
        AlarmExtension::setBeep(false);
    }
}

/**
 * @brief Resets the countdown display state and blinking.
 */
void CountdownMode::begin()
{
    beeping = false;
    blink = 0U;
    seconds = 0U;
    minutes = 0U;
    transmit();
}

/**
 * @brief Updates the countdown display and handles completion blinking and beep.
 *
 * Redraws the remaining minutes and seconds when they change. When the
 * countdown reaches zero, triggers a 1-second piezo beep, begins blinking the
 * display, and publishes a completion event.
 */
void CountdownMode::handle()
{
    if (!tick)
    {
        return;
    }
    tick = false;
    const std::chrono::system_clock::time_point target{
        std::chrono::system_clock::duration{static_cast<std::chrono::system_clock::rep>(epoch)}};
    const int64_t totalSeconds{
        std::chrono::ceil<std::chrono::seconds>(target - std::chrono::system_clock::now()).count()};
    const int64_t clamped{std::clamp<int64_t>(totalSeconds, 0LL, (99LL * 60LL) + 59LL)};
    const uint8_t relMinutes{static_cast<uint8_t>(clamped / 60LL)};
    const uint8_t relSeconds{static_cast<uint8_t>(clamped % 60LL)};
    if (relSeconds != seconds || relMinutes != minutes)
    {
        if (beeping)
        {
            beeping = false;
            AlarmExtension::setBeep(false);
        }
        minutes = relMinutes;
        seconds = relSeconds;
        blink = 0U;
        DisplayService::fillFrame(false);
        const KortlinjeFont font{};
        TextHandler(std::format("{:02d}:{:02d}", minutes, seconds), font).draw();
        if (minutes == 0U && seconds == 0U)
        {
            beeping = true;
            blink = 0xFEU;
            AlarmExtension::setBeep(true);
            JsonDocument doc{};
            doc["event"].set("done");
            DeviceService::transmit(doc.as<JsonObjectConst>(), name, false);
        }
    }
    else if (blink != 0U)
    {
        if (beeping)
        {
            beeping = false;
            AlarmExtension::setBeep(false);
        }
        --blink;
        DisplayService::invertFrame();
    }
    if (totalSeconds > 0LL || blink != 0U)
    {
        startTimer();
    }
    else
    {
        stopTimer();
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
 * @param payload Payload containing a duration in seconds or a local clock timestamp (HH:MM:SS).
 * @param source Origin of the payload.
 */
void CountdownMode::onReceive(JsonObjectConst payload, std::string_view source)
{
    static_cast<void>(source);
    if (payload["time"].is<uint32_t>())
    {
        epoch = (std::chrono::system_clock::now() + std::chrono::seconds(payload["time"].as<uint32_t>()))
                    .time_since_epoch()
                    .count();
        tick = true;
        transmit();
    }
    else if (payload["timestamp"].is<const char *>())
    {
        const std::chrono::time_point<std::chrono::system_clock> now{std::chrono::system_clock::now()};
        const time_t timer{std::chrono::system_clock::to_time_t(now)};
        tm local{};
        if (localtime_r(&timer, &local) != nullptr)
        {
            std::istringstream stream{payload["timestamp"].as<const char *>()};
            if (stream >> std::get_time(&local, "%T"))
            {
                local.tm_isdst = -1;
                std::chrono::time_point<std::chrono::system_clock> target{
                    std::chrono::system_clock::from_time_t(mktime(&local))};
                if (target < now)
                {
                    ++local.tm_mday;
                    local.tm_isdst = -1;
                    target = std::chrono::system_clock::from_time_t(mktime(&local));
                }
                epoch = target.time_since_epoch().count();
                tick = true;
                transmit();
            }
        }
    }
}

void CountdownMode::startTimer()
{
    if (!timerRunning)
    {
        timerRunning = add_repeating_timer_us(-1'000'000LL, &onTimer, this, &timer);
    }
}

void CountdownMode::stopTimer()
{
    if (timerRunning)
    {
        cancel_repeating_timer(&timer);
        timerRunning = false;
    }
}

/**
 * @brief Publishes the current countdown target clock timestamp.
 *
 * The timestamp is formatted as local time (HH:MM:SS).
 */
void CountdownMode::transmit()
{
    const std::chrono::system_clock::time_point target{
        std::chrono::system_clock::duration{static_cast<std::chrono::system_clock::rep>(epoch)}};
    const time_t timer{std::chrono::system_clock::to_time_t(std::max(target, std::chrono::system_clock::now()))};
    tm local{};
    if (localtime_r(&timer, &local) != nullptr)
    {
        std::array<char, 9U> buffer{};
        const size_t length{strftime(buffer.data(), buffer.size(), "%T", &local)};
        JsonDocument doc{};
        doc["timestamp"].set(std::string_view(buffer.data(), std::min(buffer.size(), length)));
        DeviceService::transmit(doc.as<JsonObjectConst>(), name);
    }
}

bool __time_critical_func(CountdownMode::onTimer)(repeating_timer *rt)
{
    static_cast<CountdownMode *>(rt->user_data)->tick = true;
    return true;
}
