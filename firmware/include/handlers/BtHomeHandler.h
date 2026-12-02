#pragma once

#include "constants/secrets.h"
#include "modules/HandlerModule.h"

#include <array>

class BtHomeHandler final : public HandlerModule
{
private:
    static constexpr size_t advHeaderSize{15U};
    static constexpr size_t advMaxName{31U - advHeaderSize};
    static constexpr size_t advNameLength{
        Kortlinje::device::name.size() <= advMaxName
            ? Kortlinje::device::name.size()
            : ((static_cast<uint8_t>(Kortlinje::device::name[advMaxName]) & 0xC0U) != 0x80U        ? advMaxName
               : (static_cast<uint8_t>(Kortlinje::device::name[advMaxName - 1U]) & 0xC0U) != 0x80U ? advMaxName - 1U
               : (static_cast<uint8_t>(Kortlinje::device::name[advMaxName - 2U]) & 0xC0U) != 0x80U ? advMaxName - 2U
                                                                                                   : advMaxName - 3U)};

public:
    static constexpr size_t advSize{advHeaderSize + advNameLength};
    static constexpr size_t idxHumidity{9U};
    static constexpr size_t idxTempLsb{11U};
    static constexpr size_t idxTempMsb{12U};

    [[nodiscard]] static consteval std::array<uint8_t, advHeaderSize + advNameLength> makeAdvData()
    {
        std::array<uint8_t, advHeaderSize + advNameLength> data{
            0x2U,
            0x1U,
            0x6U,
            0x9U,
            0x16U,
            0xD2U,
            0xFCU,
            0x44U,
            0x2EU,
            0U,
            0x45U,
            0U,
            0U,
            static_cast<uint8_t>(advNameLength + 1U),
            static_cast<uint8_t>(advNameLength == Kortlinje::device::name.size() ? 0x9U : 0x8U),
        };
        for (size_t idx{0U}; idx < advNameLength; ++idx)
        {
            data[advHeaderSize + idx] = static_cast<uint8_t>(Kortlinje::device::name[idx]);
        }
        return data;
    }
};
