#pragma once

#include "modules/ExtensionModule.h"
#include "services/DisplayService.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <optional>
#include <pico/time.h>
#include <span>
#include <string_view>
#include <utility>

class AlarmExtension final : public ExtensionModule
{
private:
    static constexpr size_t audioBufferSize{64U};

    static constexpr uint32_t cycleBits{13U};
    static constexpr uint32_t halfBits{18U};
    static constexpr uint32_t halfOverhead{3U};
    static constexpr uint32_t cycleMask{(0b1U << cycleBits) - 1U};
    static constexpr uint32_t halfMask{(0b1U << halfBits) - 1U};
    static constexpr uint32_t maxCycles{0b1U << cycleBits};
    static constexpr uint32_t maxHalfTicks{halfMask + halfOverhead};

    static constexpr time_t minEpoch{static_cast<time_t>(0b1ULL << 30U)};

    static constexpr uint64_t ringDurationUs{0b1ULL << 30U};
    static constexpr uint64_t snoozeDurationUs{0b1ULL << 29U};

    enum class State : uint8_t
    {
        IDLE,
        RINGING,
        SNOOZED,
    };

    struct AlarmTime
    {
        bool armed{false};
        volatile bool triggered{false};
        uint8_t hour{0U};
        uint8_t minute{0U};
        volatile alarm_id_t id{0};
        DisplayService::Symbol symbol{DisplayService::Symbol::ALARM1};
        std::span<const uint32_t> pattern{};
    };

    static inline volatile bool activeExpired{false};
    static inline bool customLoop{false};
    static inline bool dirty{false};
    static inline bool pending{true};
    static inline bool playingCustom{false};

    static inline size_t customLength{0U};

    static inline volatile alarm_id_t activeId{0};

    static inline std::atomic<bool> customDirty{false};

    static inline std::atomic_flag customLock{};

    static inline std::array<uint32_t, audioBufferSize> audioBuffer{};
    static inline std::array<uint32_t, audioBufferSize> customBuffer{};

    static inline const uint32_t *reloadAddr{audioBuffer.data()};

    static const std::array<uint32_t, 8U> patternAlarm1;
    static const std::array<uint32_t, 8U> patternAlarm2;
    static const std::array<uint32_t, 8U> patternSnooze;

    static AlarmTime alarm1;
    static AlarmTime alarm2;

    static inline const AlarmTime *activeAlarm{nullptr};

    static inline State state{State::IDLE};

    static void cancel(volatile alarm_id_t &id);
    static void clearCustom();
    static void ring(std::span<const uint32_t> pattern, const AlarmTime *source);
    static void save();
    static void schedule(AlarmTime &alarm, bool nextDay = false);
    static void setArming(AlarmTime &alarm, bool arm);
    static void setTime(AlarmTime &alarm, uint8_t hour, uint8_t minute);
    static void startAudio(std::span<const uint32_t> pattern, bool loop);
    static void stopAudio();
    static void transmit();

    [[nodiscard]] static constexpr uint32_t encode(bool sound, uint32_t halfTicks, uint32_t cycles)
    {
        const uint32_t clampedHalf{std::clamp(halfTicks, halfOverhead, maxHalfTicks)};
        const uint32_t clampedCycles{std::clamp<uint32_t>(cycles, 1U, maxCycles)};
        return (static_cast<uint32_t>(sound) << 31U) | (((clampedHalf - halfOverhead) & halfMask) << cycleBits) |
               ((clampedCycles - 1U) & cycleMask);
    }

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
    static void play(std::span<const uint32_t> pattern, bool loop = false);
    static void reschedule();
    static void setArming1(bool arm);
    static void setArming2(bool arm);
    static void setTime1(uint8_t hour, uint8_t minute);
    static void setTime2(uint8_t hour, uint8_t minute);
    static void snooze();
    static void stop();

    [[nodiscard]] static bool isArmed1();
    [[nodiscard]] static bool isArmed2();

    [[nodiscard]] static constexpr uint32_t rest(uint32_t durationMs) { return restUs(durationMs * 1'000U); }

    [[nodiscard]] static constexpr uint32_t restUs(uint32_t durationUs)
    {
        const uint64_t totalTicks{((static_cast<uint64_t>(durationUs) * SYS_CLK_HZ) + 500'000ULL) / 1'000'000ULL};
        const uint64_t maxCycleTicks{2ULL * maxHalfTicks};
        const uint64_t cycles{std::max<uint64_t>(1ULL, (totalTicks + maxCycleTicks - 1ULL) / maxCycleTicks)};
        const uint64_t halfTicks{(totalTicks + cycles) / (2ULL * cycles)};
        return encode(false, static_cast<uint32_t>(halfTicks), static_cast<uint32_t>(cycles));
    }

    [[nodiscard]] static constexpr uint32_t tone(uint32_t freqHz, uint32_t durationUs)
    {
        if (freqHz == 0U)
        {
            return restUs(durationUs);
        }
        const uint32_t rawHalfTicks{(SYS_CLK_HZ + freqHz) / (2U * freqHz)};
        const uint32_t halfTicks{std::clamp(rawHalfTicks, halfOverhead, maxHalfTicks)};
        const uint64_t numerator{(static_cast<uint64_t>(durationUs) * SYS_CLK_HZ) + (1'000'000ULL * halfTicks)};
        const uint64_t cycles{numerator / (2'000'000ULL * halfTicks)};
        return encode(true, halfTicks, static_cast<uint32_t>(cycles));
    }
};
