#include "modes/StreamMode.h"

#include "services/DisplayService.h"

#include <array>

StreamMode::~StreamMode()
{
    if (pcb != nullptr)
    {
        udp_recv(pcb, nullptr, nullptr);
        udp_remove(pcb);
        pcb = nullptr;
    }
}

/**
 * @brief Starts UDP listening on the Distributed Display Protocol port (4048).
 */
void StreamMode::begin()
{
    pcb = udp_new_ip_type(IPADDR_TYPE_ANY);
    if (pcb != nullptr)
    {
        if (udp_bind(pcb, IP_ANY_TYPE, 4'048U) == err_enum_t::ERR_OK)
        {
            udp_recv(pcb, &onPacket, nullptr);
        }
        else
        {
            udp_remove(pcb);
            pcb = nullptr;
        }
    }
}

/**
 * @brief Processes a 1-bit Distributed Display Protocol packet and updates the display frame.
 */
void StreamMode::onPacket(void *arg, udp_pcb *pcb, pbuf *p, const ip_addr_t *addr, uint16_t port)
{
    static_cast<void>(arg);
    static_cast<void>(pcb);
    static_cast<void>(addr);
    static_cast<void>(port);
    if (p != nullptr)
    {
        if (p->tot_len != 0U)
        {
            const uint16_t header{static_cast<uint16_t>((pbuf_get_at(p, 0U) & (0b1U << 4U)) == 0U ? 10U : 14U)};
            if (p->tot_len == header + Display::grid::bytes)
            {
                std::array<uint8_t, Display::grid::bytes> frame{};
                pbuf_copy_partial(p, frame.data(), static_cast<uint16_t>(frame.size()), header);
                DisplayService::setFrame(frame);
            }
        }
        pbuf_free(p);
    }
}
