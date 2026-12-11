#include "extensions/EventStreamExtension.h"

#include "services/DeviceService.h"

#include <cstddef>
#include <pico/cyw43_arch.h>
#include <string>

void EventStreamExtension::begin() { WebServerService::onStream(WebServerService::Method::Get, "/events", &onGet); }

void EventStreamExtension::closeSocket(WebServerService::RawSocket &slot)
{
    cyw43_arch_lwip_begin();
    if (slot.pcb != nullptr)
    {
        tcp_pcb *const pcb{slot.pcb};
        slot.pcb = nullptr;
        tcp_arg(pcb, nullptr);
        tcp_recv(pcb, nullptr);
        tcp_err(pcb, nullptr);
        if (tcp_close(pcb) != err_enum_t::ERR_OK)
        {
            tcp_abort(pcb);
        }
    }
    if (slot.rxHead != nullptr)
    {
        pbuf_free(slot.rxHead);
        slot.rxHead = nullptr;
    }
    slot.rxOffset = 0U;
    slot.peerClosed = false;
    cyw43_arch_lwip_end();
}

void EventStreamExtension::formatEvent(std::string &out, std::string_view event, JsonObjectConst payload)
{
    static constexpr std::string_view eventPrefix{"event: "};
    static constexpr std::string_view dataPrefix{"\ndata: "};
    static constexpr std::string_view suffix{"\n\n"};
    out.clear();
    out.reserve(eventPrefix.size() + event.size() + dataPrefix.size() + measureJson(payload) + suffix.size());
    out.append(eventPrefix);
    out.append(event);
    out.append(dataPrefix);
    serializeJson(payload, out);
    out.append(suffix);
}

void EventStreamExtension::onGet(WebServerService::Request &request)
{
    static constexpr std::string_view responseHeaders{"HTTP/1.1 200 OK\r\n"
                                                      "Content-Type: text/event-stream\r\n"
                                                      "Cache-Control: no-cache\r\n"
                                                      "Connection: keep-alive\r\n"
                                                      "\r\n"};
    for (WebServerService::RawSocket &slot : clients)
    {
        cyw43_arch_lwip_begin();
        const bool alive{slot.pcb != nullptr && !slot.peerClosed};
        cyw43_arch_lwip_end();
        if (alive)
        {
            continue;
        }
        closeSocket(slot);
        if (!request.takeSocket(slot, &slot, &onTcpRecv, &onTcpErr))
        {
            closeSocket(slot);
            return;
        }
        bool headOk{false};
        cyw43_arch_lwip_begin();
        if (slot.rxHead != nullptr)
        {
            if (slot.pcb != nullptr)
            {
                tcp_recved(slot.pcb, static_cast<uint16_t>(slot.rxHead->tot_len - slot.rxOffset));
            }
            pbuf_free(slot.rxHead);
            slot.rxHead = nullptr;
            slot.rxOffset = 0U;
        }
        if (slot.pcb != nullptr && !slot.peerClosed &&
            tcp_write(slot.pcb, responseHeaders.data(), static_cast<uint16_t>(responseHeaders.size()), 0U) ==
                err_enum_t::ERR_OK)
        {
            static_cast<void>(tcp_output(slot.pcb));
            headOk = true;
        }
        cyw43_arch_lwip_end();
        if (!headOk)
        {
            closeSocket(slot);
            return;
        }
        std::string frame{};
        for (const JsonPairConst pair : DeviceService::getTransmits())
        {
            if (!pair.value().is<JsonObjectConst>())
            {
                continue;
            }
            formatEvent(
                frame, std::string_view{pair.key().c_str(), pair.key().size()}, pair.value().as<JsonObjectConst>());
            writeEvent(slot, frame);
        }
        return;
    }
    request.send(WebServerService::Status::ServiceUnavailable);
}

void EventStreamExtension::onTcpErr(void *arg, err_t err)
{
    static_cast<void>(err);
    if (auto *const slot{static_cast<WebServerService::RawSocket *>(arg)}; slot != nullptr)
    {
        slot->pcb = nullptr;
        slot->peerClosed = true;
    }
}

err_t EventStreamExtension::onTcpRecv(void *arg, tcp_pcb *tpcb, pbuf *p, err_t err)
{
    auto *const slot{static_cast<WebServerService::RawSocket *>(arg)};
    if (slot == nullptr || tpcb != slot->pcb)
    {
        if (p != nullptr)
        {
            pbuf_free(p);
        }
        return err_enum_t::ERR_OK;
    }
    if (p == nullptr)
    {
        slot->peerClosed = true;
        return err_enum_t::ERR_OK;
    }
    if (err == err_enum_t::ERR_OK)
    {
        tcp_recved(tpcb, p->tot_len);
    }
    pbuf_free(p);
    return err_enum_t::ERR_OK;
}

void EventStreamExtension::onTransmit(JsonObjectConst payload, std::string_view source)
{
    std::string frame{};
    for (WebServerService::RawSocket &slot : clients)
    {
        cyw43_arch_lwip_begin();
        const bool hasPcb{slot.pcb != nullptr};
        const bool closed{slot.peerClosed};
        cyw43_arch_lwip_end();
        if (!hasPcb || closed)
        {
            if (hasPcb)
            {
                closeSocket(slot);
            }
            continue;
        }
        if (frame.empty())
        {
            formatEvent(frame, source, payload);
        }
        writeEvent(slot, frame);
    }
}

void EventStreamExtension::writeEvent(WebServerService::RawSocket &slot, std::string_view frame)
{
    cyw43_arch_lwip_begin();
    if (slot.pcb != nullptr && !slot.peerClosed && static_cast<size_t>(tcp_sndbuf(slot.pcb)) >= frame.size() &&
        tcp_write(slot.pcb, frame.data(), static_cast<uint16_t>(frame.size()), TCP_WRITE_FLAG_COPY) ==
            err_enum_t::ERR_OK)
    {
        static_cast<void>(tcp_output(slot.pcb));
    }
    cyw43_arch_lwip_end();
}
