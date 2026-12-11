#pragma once

#include "modules/ModeModule.h"

#include <cstdint>
#include <lwip/udp.h>
#include <string_view>

class StreamMode final : public ModeModule
{
private:
    udp_pcb *pcb{nullptr};

    static void onPacket(void *arg, udp_pcb *pcb, pbuf *p, const ip_addr_t *addr, uint16_t port);

public:
    static constexpr std::string_view name{"Stream"};

    explicit StreamMode() : ModeModule(name) {};
    ~StreamMode() override;

    void begin() override;
};
