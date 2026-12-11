#pragma once

#include "modules/ExtensionModule.h"

#include <hardware/pio.h>
#include <pico/time.h>
#include <string_view>

class AlarmExtension final : public ExtensionModule
{
private:
    enum class State : uint8_t
    {
        IDLE,
        RINGING,
        SNOOZED
    };

    struct AlarmTime
    {
        bool armed{false};
        uint8_t hour{0U};
        uint8_t minute{0U};
        alarm_id_t id{0};
    };

    static inline volatile bool beeping{false};
    static inline volatile bool beepRequested{false};
    static inline bool lastBeepRequested{false};
    static inline bool pending{true};

    static inline volatile alarm_id_t activeId{0};

    static inline AlarmTime alarm1{armed : false, hour : 0U, minute : 0U, id : 0};
    static inline AlarmTime alarm2{armed : false, hour : 0U, minute : 0U, id : 0};

    static inline volatile State state{State::IDLE};

    void transmit();

    static void cancel(volatile alarm_id_t &id);
    static void ring();
    static void save();
    static void schedule(AlarmTime &alarm);

    [[nodiscard]] static int64_t onActive(alarm_id_t id, void *user_data);
    [[nodiscard]] static int64_t onSchedule(alarm_id_t id, void *user_data);

    [[nodiscard]] static time_t getEpoch(time_t now, const AlarmTime &config);

    [[nodiscard]] static std::optional<std::pair<uint8_t, uint8_t>> parseTime(std::string_view value);

public:
    static constexpr std::string_view name{"Alarm"};

    explicit AlarmExtension() : ExtensionModule(name) {};

    void configure() override;
    void begin() override;
    void handle() override;
    void onHomeAssistant(JsonDocument &discovery, std::string_view unique) override;
    void onReceive(JsonObjectConst payload, std::string_view source) override;

    static void dismiss();
    static void reschedule();
    static void setArming1(bool arm);
    static void setArming2(bool arm);
    static void setBeep(bool enable);
    static void setTime1(uint8_t hour, uint8_t minute);
    static void setTime2(uint8_t hour, uint8_t minute);
    static void snooze();

    [[nodiscard]] static bool isArmed1();
    [[nodiscard]] static bool isArmed2();
};
