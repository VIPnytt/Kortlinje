#pragma once

#include "modules/ModeModule.h"
#include "modules/ServiceModule.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <pico/time.h>
#include <span>
#include <string>
#include <string_view>

class ModesService final : public ServiceModule
{
public:
    static constexpr std::string_view name{"Modes"};

    explicit ModesService() : ServiceModule(name) {};

    void configure();
    void begin();
    void handle();
    void handle0();

    static bool cancelAlarm(alarm_id_t id);
    static bool cancelTimer();
    static void onHomeAssistant(JsonDocument &discovery, std::string_view unique);
    static void onReceive(JsonObjectConst payload, std::string_view source);
    static void setActive(bool _active);
    static void setMode(std::string_view modeName, bool power = true, bool splash = true);
    static void setModeNext();
    static void setModePrevious();

    [[nodiscard]] static bool addTimer(int64_t delayUs, repeating_timer_callback_t callback);
    [[nodiscard]] static bool getActive();

    [[nodiscard]] static alarm_id_t addAlarm(uint64_t us, alarm_callback_t callback);

    [[nodiscard]] static ModeModule *getMode();

    [[nodiscard]] static std::span<const std::string_view> getCollection();

    [[nodiscard]] static std::unique_ptr<ModeModule> getMode(std::string_view modeName);

private:
    static inline volatile bool active{true};
    static inline volatile bool busy{false};
    static inline volatile bool pending{false};
    static inline bool scheduled{false};
    static inline volatile bool tick{false};

    static inline volatile alarm_id_t alarmId{0};

    static inline alarm_pool_t *alarmPool{nullptr};

    static inline repeating_timer_t timer{};

    static inline std::atomic<bool> resetRequested{false};
    static inline std::atomic<bool> stopPlaylist{false};
    static inline std::atomic<const char *> pendingSave{nullptr};

    static inline std::unique_ptr<ModeModule> mode{};

    static void cancelAlarm();
    static void transmit();

    [[nodiscard]] static int64_t onAlarm(alarm_id_t id, void *user_data);
};
