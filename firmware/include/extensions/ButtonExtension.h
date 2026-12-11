#pragma once

#include "constants/secrets.h"
#include "modules/ExtensionModule.h"
#include "services/DisplayService.h"

#include <array>
#include <hardware/dma.h>

class ButtonExtension final : public ExtensionModule
{
private:
    static constexpr std::array<DisplayService::Brightness, 5U> steps{
        DisplayService::Brightness::DUTY1,
        DisplayService::Brightness::DUTY2,
        DisplayService::Brightness::DUTY4,
        DisplayService::Brightness::DUTY10,
        DisplayService::Brightness::DUTY14,
    };

    enum class ButtonPress : uint8_t
    {
        NONE,
        ALARM,
        BRIGHTNESS,
        CYCLE,
        DISMISS,
        DOWN,
        SET,
        SNOOZE,
        UP,
        UNKNOWN,
    };

    struct Ladder
    {
        volatile bool pressed{false};
        volatile bool ready{false};
        uint8_t margin{0U};
        uint16_t high{0U};
        uint16_t idle{0U};
        uint16_t low{0U};
        uint16_t medium{0U};
        const uint input{0U};
        const ButtonPress _high{ButtonPress::UNKNOWN};
        const ButtonPress _low{ButtonPress::UNKNOWN};
        const ButtonPress _medium{ButtonPress::UNKNOWN};
        const ButtonPress _zero{ButtonPress::UNKNOWN};
        volatile ButtonPress state{ButtonPress::UNKNOWN};
    };

    static inline volatile uint16_t raw{0U};

    static inline Ladder rear{
        pressed : false,
        ready : false,
        margin : 0U,
        high : 0U,
        idle : 0U,
        low : 0U,
        medium : 0U,
        input : Kortlinje::pin::button_rear - (Kortlinje::pin::button_rear >= 40U ? 40U : 26U),
        _high : ButtonPress::DOWN,
        _low : ButtonPress::ALARM,
        _medium : ButtonPress::UP,
        _zero : ButtonPress::SET,
        state : ButtonPress::NONE,
    };
    static inline Ladder top{
        pressed : false,
        ready : false,
        margin : 0U,
        high : 0U,
        idle : 0U,
        low : 0U,
        medium : 0U,
        input : Kortlinje::pin::button_top - (Kortlinje::pin::button_top >= 40U ? 40U : 26U),
        _high : ButtonPress::CYCLE,
        _low : ButtonPress::DISMISS,
        _medium : ButtonPress::BRIGHTNESS,
        _zero : ButtonPress::SNOOZE,
        state : ButtonPress::NONE,
    };
    static inline Ladder *active{&rear};

    void alarm();
    void brightness();
    void config();
    void cycle();
    void dismiss();
    void minus();
    void plus();
    void process(ButtonPress button);
    void snooze();

    static void onIrq();

public:
    static constexpr std::string_view name{"Button"};

    explicit ButtonExtension() : ExtensionModule(name) {};

    void configure() override;
    void begin() override;
    void handle() override;

    static void releaseAdc();

    [[nodiscard]] static bool tryAcquireAdc(bool force = false);
};
