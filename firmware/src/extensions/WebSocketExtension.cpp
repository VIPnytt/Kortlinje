#include "extensions/WebSocketExtension.h"

#include "services/ConnectivityService.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <ctime>
#include <pico/cyw43_arch.h>
#include <pico/platform.h>
#include <string>
#include <sys/time.h>

std::array<WebSocketExtension::Slot, 0b1U << 2U> WebSocketExtension::slots{};

void WebSocketExtension::begin() { WebServerService::onStream(WebServerService::Method::Get, "/ws", &onGet); }

void WebSocketExtension::handle()
{
    for (Slot &slot : slots)
    {
        if (!slot.active)
        {
            continue;
        }
        pollFrames(slot);
        if (slot.isDead())
        {
            slot.resetAll();
        }
    }
    if (render && pending && hasClients())
    {
        pending = false;
        const auto frame{DisplayService::getFrame()};
        render = false;
        if (!binaryAll(frame))
        {
            ++interval;
            render = true;
        }
        add_alarm_in_us(interval, &onAlarm, this, true);
    }
}

std::span<const uint8_t> WebSocketExtension::asBytes(std::string_view sv)
{
    return {reinterpret_cast<const uint8_t *>(sv.data()), sv.size()};
}

bool WebSocketExtension::binaryAll(std::span<const uint8_t> payload)
{
    bool allSent{true};
    for (Slot &slot : slots)
    {
        if (slot.active)
        {
            allSent &= sendFrame(slot, Opcode::Binary, payload);
        }
    }
    return allSent;
}

bool WebSocketExtension::hasClients() { return std::ranges::any_of(slots, &Slot::isOpen); }

constexpr bool WebSocketExtension::isControl(uint8_t opcode) { return (opcode & controlBit) != 0U; }

constexpr std::array<char, 28U> WebSocketExtension::makeAcceptKey(std::string_view clientKey)
{
    static constexpr std::string_view guid{"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"};
    static constexpr std::string_view b64{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};

    std::array<uint8_t, 128U> padded{};
    const size_t keyLen{std::min<size_t>(clientKey.size(), padded.size() - guid.size() - 9U)};
    const size_t totalLen{keyLen + guid.size()};
    for (size_t i{0U}; i < keyLen; ++i)
    {
        padded[i] = static_cast<uint8_t>(clientKey[i]);
    }
    for (size_t i{0U}; i < guid.size(); ++i)
    {
        padded[keyLen + i] = static_cast<uint8_t>(guid[i]);
    }
    padded[totalLen] = 0x80U;
    const size_t paddedLen{totalLen + 9U <= 64U ? 64U : 128U};
    const uint64_t bitLen{static_cast<uint64_t>(totalLen) * 8ULL};
    for (size_t i{0U}; i < 8U; ++i)
    {
        padded[paddedLen - 1U - i] = static_cast<uint8_t>(bitLen >> (i * 8U));
    }

    std::array<uint32_t, 5U> h{0x67452301U, 0xEFCDAB89U, 0x98BADCFEU, 0x10325476U, 0xC3D2E1F0U};
    std::array<uint32_t, 80U> w{};
    for (size_t offset{0U}; offset < paddedLen; offset += 64U)
    {
        for (size_t i{0U}; i < 16U; ++i)
        {
            const size_t base{offset + (i * 4U)};
            w[i] = (static_cast<uint32_t>(padded[base]) << 24U) | (static_cast<uint32_t>(padded[base + 1U]) << 16U) |
                   (static_cast<uint32_t>(padded[base + 2U]) << 8U) | static_cast<uint32_t>(padded[base + 3U]);
        }
        for (size_t i{16U}; i < 80U; ++i)
        {
            w[i] = std::rotl(w[i - 3U] ^ w[i - 8U] ^ w[i - 14U] ^ w[i - 16U], 1);
        }
        uint32_t a{h[0U]};
        uint32_t b{h[1U]};
        uint32_t c{h[2U]};
        uint32_t d{h[3U]};
        uint32_t e{h[4U]};
        for (size_t i{0U}; i < 80U; ++i)
        {
            uint32_t f{0U};
            uint32_t k{0U};
            if (i < 20U)
            {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999U;
            }
            else if (i < 40U)
            {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1U;
            }
            else if (i < 60U)
            {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDCU;
            }
            else
            {
                f = b ^ c ^ d;
                k = 0xCA62C1D6U;
            }
            const uint32_t temp{std::rotl(a, 5) + f + e + k + w[i]};
            e = d;
            d = c;
            c = std::rotl(b, 30);
            b = a;
            a = temp;
        }
        h[0U] += a;
        h[1U] += b;
        h[2U] += c;
        h[3U] += d;
        h[4U] += e;
    }

    std::array<uint8_t, 20U> digest{};
    for (size_t i{0U}; i < 5U; ++i)
    {
        digest[(i * 4U) + 0U] = static_cast<uint8_t>(h[i] >> 24U);
        digest[(i * 4U) + 1U] = static_cast<uint8_t>(h[i] >> 16U);
        digest[(i * 4U) + 2U] = static_cast<uint8_t>(h[i] >> 8U);
        digest[(i * 4U) + 3U] = static_cast<uint8_t>(h[i]);
    }

    std::array<char, 28U> out{};
    for (size_t i{0U}, j{0U}; i < digest.size(); i += 3U)
    {
        const uint32_t b0{digest[i]};
        const uint32_t b1{i + 1U < digest.size() ? digest[i + 1U] : 0U};
        const uint32_t b2{i + 2U < digest.size() ? digest[i + 2U] : 0U};
        const uint32_t v{(b0 << 16U) | (b1 << 8U) | b2};
        out[j++] = b64[(v >> 18U) & 0x3FU];
        out[j++] = b64[(v >> 12U) & 0x3FU];
        out[j++] = b64[(v >> 6U) & 0x3FU];
        out[j++] = (i + 2U < digest.size()) ? b64[v & 0x3FU] : '=';
    }
    return out;
}

int64_t __time_critical_func(WebSocketExtension::onAlarm)(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    auto *self{static_cast<WebSocketExtension *>(user_data)};
    self->pending = true;
    return 0LL;
}

void WebSocketExtension::onConnect(Slot &slot)
{
    const JsonObjectConst transmits{DeviceService::getTransmits()};
    std::string message{};
    message.reserve(measureJson(transmits));
    serializeJson(transmits, message);
    static_cast<void>(sendFrame(slot, Opcode::Text, asBytes(message)));
    render = true;
}

void WebSocketExtension::onGet(WebServerService::Request &request)
{
    constexpr auto rfc6455Check{makeAcceptKey("dGhlIHNhbXBsZSBub25jZQ==")};
    static_assert(std::string_view{rfc6455Check.data(), rfc6455Check.size()} == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");

    const std::string_view key{request.webSocketKey()};
    if (!request.isWebSocketUpgrade() || key.empty())
    {
        request.send(WebServerService::Status::BadRequest);
        return;
    }
    Slot *target{nullptr};
    for (Slot &slot : slots)
    {
        if (slot.isDead())
        {
            slot.resetAll();
        }
        if (!slot.active && target == nullptr)
        {
            target = &slot;
        }
    }
    if (target == nullptr)
    {
        request.send(WebServerService::Status::ServiceUnavailable);
        return;
    }
    const auto acceptKey{makeAcceptKey(key)};
    static constexpr std::string_view prefix{"HTTP/1.1 101 Switching Protocols\r\n"
                                             "Upgrade: websocket\r\n"
                                             "Connection: Upgrade\r\n"
                                             "Sec-WebSocket-Accept: "};
    static constexpr std::string_view suffix{"\r\n\r\n"};
    std::array<char, prefix.size() + 28U + suffix.size()> response{};
    char *it{std::copy_n(prefix.data(), prefix.size(), response.data())};
    it = std::copy_n(acceptKey.data(), acceptKey.size(), it);
    std::copy_n(suffix.data(), suffix.size(), it);
    target->resetAll();
    if (!request.takeSocket(target->socket, target, &onTcpRecv, &onTcpErr))
    {
        target->resetAll();
        return;
    }
    bool sent{false};
    cyw43_arch_lwip_begin();
    if (target->socket.pcb != nullptr && !target->socket.peerClosed &&
        tcp_write(target->socket.pcb, response.data(), static_cast<uint16_t>(response.size()), TCP_WRITE_FLAG_COPY) ==
            err_enum_t::ERR_OK)
    {
        static_cast<void>(tcp_output(target->socket.pcb));
        sent = true;
    }
    cyw43_arch_lwip_end();
    if (!sent)
    {
        target->resetAll();
        return;
    }
    target->active = true;
    target->resetFrameParser();
    onConnect(*target);
}

void WebSocketExtension::onMessage(bool isBinary, std::span<const uint8_t> payload)
{
    JsonDocument doc{};
    if (!isBinary && deserializeJson(doc, payload.data(), payload.size()) == DeserializationError::Code::Ok &&
        doc.is<JsonObjectConst>())
    {
        for (const JsonPairConst pair : doc.as<JsonObjectConst>())
        {
            if (pair.value().is<JsonObjectConst>())
            {
                DeviceService::receive(
                    pair.value().as<JsonObjectConst>(), name, std::string_view{pair.key().c_str(), pair.key().size()});
            }
        }
    }
    else if (isBinary && payload.size() >= sizeof(int64_t) && time(nullptr) < static_cast<time_t>(0b1U << 30U))
    {
        int64_t epoch{};
        std::memcpy(&epoch, payload.data(), sizeof(epoch));
        const timeval tv{.tv_sec = static_cast<time_t>(epoch), .tv_usec = 0L};
        settimeofday(&tv, nullptr);
        ConnectivityService::onTimeOfDay();
    }
}

void WebSocketExtension::onTcpErr(void *arg, err_t err)
{
    static_cast<void>(err);
    if (auto *const slot{static_cast<Slot *>(arg)}; slot != nullptr)
    {
        slot->socket.pcb = nullptr;
        slot->socket.peerClosed = true;
    }
}

err_t WebSocketExtension::onTcpRecv(void *arg, tcp_pcb *tpcb, pbuf *p, err_t err)
{
    auto *const slot{static_cast<Slot *>(arg)};
    if (slot == nullptr || tpcb != slot->socket.pcb)
    {
        if (p != nullptr)
        {
            pbuf_free(p);
        }
        return err_enum_t::ERR_OK;
    }
    if (p == nullptr)
    {
        slot->socket.peerClosed = true;
        return err_enum_t::ERR_OK;
    }
    if (err != err_enum_t::ERR_OK)
    {
        pbuf_free(p);
        return err_enum_t::ERR_OK;
    }
    if (slot->socket.rxHead == nullptr)
    {
        slot->socket.rxHead = p;
    }
    else
    {
        pbuf_cat(slot->socket.rxHead, p);
    }
    return err_enum_t::ERR_OK;
}

void WebSocketExtension::onTransmit(JsonObjectConst payload, std::string_view source)
{
    if (!hasClients())
    {
        return;
    }
    JsonDocument doc{};
    doc[source].set(payload);
    std::string message{};
    message.reserve(measureJson(doc));
    serializeJson(doc, message);
    static_cast<void>(textAll(message));
}

void WebSocketExtension::pollFrames(Slot &slot)
{
    while (slot.active)
    {
        switch (slot.stage)
        {
        case FrameStage::Header:
        {
            if (!readIntoScratch(slot))
            {
                return;
            }
            const uint8_t b0{slot.scratch[0U]};
            const uint8_t b1{slot.scratch[1U]};
            slot.frameFin = (b0 & finBit) != 0U;
            slot.frameOpcode = b0 & opcodeMask;
            const bool masked{(b1 & maskBit) != 0U};
            const uint8_t len7{static_cast<uint8_t>(b1 & lenMask)};
            if ((b0 & rsvMask) != 0U || !masked)
            {
                sendCloseAndDrop(slot, closeProtocolError);
                return;
            }
            if (isControl(slot.frameOpcode))
            {
                if (!slot.frameFin || len7 > maxShortLen ||
                    (slot.frameOpcode != Opcode::Close && slot.frameOpcode != Opcode::Ping &&
                     slot.frameOpcode != Opcode::Pong))
                {
                    sendCloseAndDrop(slot, closeProtocolError);
                    return;
                }
            }
            else if (slot.frameOpcode == Opcode::Continuation)
            {
                if (slot.messageOpcode == 0U)
                {
                    sendCloseAndDrop(slot, closeProtocolError);
                    return;
                }
            }
            else if (slot.frameOpcode == Opcode::Text || slot.frameOpcode == Opcode::Binary)
            {
                if (slot.messageOpcode != 0U)
                {
                    sendCloseAndDrop(slot, closeProtocolError);
                    return;
                }
                slot.messageOpcode = slot.frameOpcode;
                slot.messageBuffer.clear();
            }
            else
            {
                sendCloseAndDrop(slot, closeProtocolError);
                return;
            }
            if (len7 <= maxShortLen)
            {
                slot.framePayloadLen = len7;
                slot.expect(FrameStage::Mask, 4U);
            }
            else
            {
                slot.expect(FrameStage::ExtLen, len7 == extLen16 ? 2U : 8U);
            }
        }
        break;
        case FrameStage::ExtLen:
            if (!readIntoScratch(slot))
            {
                return;
            }
            if (slot.scratchNeed == 8U && (slot.scratch[0U] & msbBit) != 0U)
            {
                sendCloseAndDrop(slot, closeProtocolError);
                return;
            }
            slot.framePayloadLen = 0U;
            for (uint8_t i{0U}; i < slot.scratchNeed; ++i)
            {
                slot.framePayloadLen = (slot.framePayloadLen << 8U) | slot.scratch[i];
            }
            slot.expect(FrameStage::Mask, 4U);
            break;
        case FrameStage::Mask:
            if (!readIntoScratch(slot))
            {
                return;
            }
            std::memcpy(slot.maskKey.data(), slot.scratch.data(), slot.maskKey.size());
            if (!isControl(slot.frameOpcode))
            {
                if (slot.framePayloadLen > maxPayloadSize ||
                    slot.messageBuffer.size() > maxPayloadSize - slot.framePayloadLen)
                {
                    sendCloseAndDrop(slot, closeMessageTooBig);
                    return;
                }
                slot.frameOffset = slot.messageBuffer.size();
                slot.messageBuffer.resize(slot.frameOffset + slot.framePayloadLen);
            }
            slot.framePayloadRead = 0U;
            slot.stage = FrameStage::Payload;
            break;
        case FrameStage::Payload:
        {
            uint8_t *const dst{isControl(slot.frameOpcode) ? slot.controlBuffer.data()
                                                           : slot.messageBuffer.data() + slot.frameOffset};
            while (slot.framePayloadRead < slot.framePayloadLen)
            {
                const size_t n{
                    readSocket(slot, {dst + slot.framePayloadRead, slot.framePayloadLen - slot.framePayloadRead})};
                if (n == 0U)
                {
                    return;
                }
                for (size_t i{0U}; i < n; ++i)
                {
                    dst[slot.framePayloadRead + i] ^= slot.maskKey[(slot.framePayloadRead + i) & 3U];
                }
                slot.framePayloadRead += n;
            }
            const uint8_t opcode{slot.frameOpcode};
            const bool fin{slot.frameFin};
            const size_t controlLen{slot.framePayloadLen};
            slot.resetFrameParser();
            if (opcode == Opcode::Close)
            {
                const uint16_t code{controlLen >= 2U
                                        ? static_cast<uint16_t>((static_cast<uint16_t>(slot.controlBuffer[0U]) << 8U) |
                                                                slot.controlBuffer[1U])
                                        : closeNormal};
                sendCloseAndDrop(slot, code);
                return;
            }
            if (opcode == Opcode::Ping)
            {
                static_cast<void>(sendFrame(slot, Opcode::Pong, std::span{slot.controlBuffer}.first(controlLen)));
            }
            else if (fin && opcode != Opcode::Pong)
            {
                const bool isBinary{slot.messageOpcode == Opcode::Binary};
                slot.messageOpcode = 0U;
                onMessage(isBinary, slot.messageBuffer);
                slot.messageBuffer.clear();
                if (slot.messageBuffer.capacity() > 0b1U << 9U)
                {
                    slot.messageBuffer.shrink_to_fit();
                }
            }
        }
        break;
        }
    }
}

bool WebSocketExtension::readIntoScratch(Slot &slot)
{
    const size_t got{readSocket(
        slot, {slot.scratch.data() + slot.scratchGot, static_cast<size_t>(slot.scratchNeed - slot.scratchGot)})};
    slot.scratchGot += static_cast<uint8_t>(got);
    return slot.scratchGot == slot.scratchNeed;
}

size_t WebSocketExtension::readSocket(Slot &slot, std::span<uint8_t> dst)
{
    if (dst.empty())
    {
        return 0U;
    }
    size_t copied{0U};
    cyw43_arch_lwip_begin();
    while (slot.socket.rxHead != nullptr && copied < dst.size())
    {
        pbuf *const head{slot.socket.rxHead};
        const size_t avail{static_cast<size_t>(head->len - slot.socket.rxOffset)};
        const size_t chunk{std::min(dst.size() - copied, avail)};
        if (chunk > 0U)
        {
            std::memcpy(dst.data() + copied, static_cast<const uint8_t *>(head->payload) + slot.socket.rxOffset, chunk);
            copied += chunk;
            slot.socket.rxOffset += static_cast<uint16_t>(chunk);
        }
        if (slot.socket.rxOffset >= head->len)
        {
            pbuf *const next{head->next};
            if (next != nullptr)
            {
                pbuf_ref(next);
            }
            pbuf_free(head);
            slot.socket.rxHead = next;
            slot.socket.rxOffset = 0U;
        }
    }
    if (copied > 0U && slot.socket.pcb != nullptr)
    {
        tcp_recved(slot.socket.pcb, static_cast<uint16_t>(copied));
    }
    cyw43_arch_lwip_end();
    return copied;
}

void WebSocketExtension::sendCloseAndDrop(Slot &slot, uint16_t statusCode)
{
    const std::array<uint8_t, 2U> payload{
        static_cast<uint8_t>((statusCode >> 8U) & 0xFFU),
        static_cast<uint8_t>(statusCode & 0xFFU),
    };
    static_cast<void>(sendFrame(slot, Opcode::Close, payload));
    slot.resetAll();
}

bool WebSocketExtension::sendFrame(Slot &slot, uint8_t opcode, std::span<const uint8_t> payload)
{
    if (!slot.active || payload.size() > 65'535U)
    {
        return false;
    }
    std::array<uint8_t, 4U> header{static_cast<uint8_t>(finBit | (opcode & opcodeMask))};
    size_t headerLen{2U};
    if (payload.size() <= maxShortLen)
    {
        header[1U] = static_cast<uint8_t>(payload.size());
    }
    else
    {
        header[1U] = extLen16;
        header[2U] = static_cast<uint8_t>((payload.size() >> 8U) & 0xFFU);
        header[3U] = static_cast<uint8_t>(payload.size() & 0xFFU);
        headerLen = 4U;
    }
    const size_t total{headerLen + payload.size()};
    bool ok{false};
    bool desynced{false};
    cyw43_arch_lwip_begin();
    if (slot.socket.pcb != nullptr && !slot.socket.peerClosed &&
        static_cast<size_t>(tcp_sndbuf(slot.socket.pcb)) >= total)
    {
        const uint8_t headFlags{
            static_cast<uint8_t>(TCP_WRITE_FLAG_COPY | (payload.empty() ? 0U : TCP_WRITE_FLAG_MORE))};
        if (tcp_write(slot.socket.pcb, header.data(), static_cast<uint16_t>(headerLen), headFlags) ==
            err_enum_t::ERR_OK)
        {
            if (payload.empty() || tcp_write(slot.socket.pcb,
                                             payload.data(),
                                             static_cast<uint16_t>(payload.size()),
                                             TCP_WRITE_FLAG_COPY) == err_enum_t::ERR_OK)
            {
                static_cast<void>(tcp_output(slot.socket.pcb));
                ok = true;
            }
            else
            {
                desynced = true;
            }
        }
    }
    cyw43_arch_lwip_end();
    if (desynced)
    {
        slot.resetAll();
    }
    return ok;
}

bool WebSocketExtension::textAll(std::string_view payload)
{
    const std::span<const uint8_t> bytes{asBytes(payload)};
    bool allSent{true};
    for (Slot &slot : slots)
    {
        if (slot.active)
        {
            allSent &= sendFrame(slot, Opcode::Text, bytes);
        }
    }
    return allSent;
}

void WebSocketExtension::Slot::expect(FrameStage next, uint8_t bytes)
{
    stage = next;
    scratchNeed = bytes;
    scratchGot = 0U;
}

bool WebSocketExtension::Slot::isDead() const
{
    if (!active)
    {
        return false;
    }
    cyw43_arch_lwip_begin();
    const bool dead{socket.pcb == nullptr || (socket.peerClosed && socket.rxHead == nullptr)};
    cyw43_arch_lwip_end();
    return dead;
}

bool WebSocketExtension::Slot::isOpen() const
{
    if (!active)
    {
        return false;
    }
    cyw43_arch_lwip_begin();
    const bool open{socket.pcb != nullptr && !socket.peerClosed};
    cyw43_arch_lwip_end();
    return open;
}

void WebSocketExtension::Slot::resetAll()
{
    cyw43_arch_lwip_begin();
    if (socket.pcb != nullptr)
    {
        tcp_pcb *const pcb{socket.pcb};
        socket.pcb = nullptr;
        tcp_arg(pcb, nullptr);
        tcp_recv(pcb, nullptr);
        tcp_err(pcb, nullptr);
        if (tcp_close(pcb) != err_enum_t::ERR_OK)
        {
            tcp_abort(pcb);
        }
    }
    if (socket.rxHead != nullptr)
    {
        pbuf_free(socket.rxHead);
        socket.rxHead = nullptr;
    }
    socket.rxOffset = 0U;
    socket.peerClosed = false;
    cyw43_arch_lwip_end();
    *this = {};
}

void WebSocketExtension::Slot::resetFrameParser()
{
    expect(FrameStage::Header, 2U);
    frameFin = false;
    frameOpcode = 0U;
    framePayloadLen = 0U;
    framePayloadRead = 0U;
    frameOffset = 0U;
}
