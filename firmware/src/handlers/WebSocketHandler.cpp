#include "handlers/WebSocketHandler.h"

#include <algorithm>
#include <bearssl/bearssl_hash.h>
#include <cstring>
#include <utility>

void WebSocketHandler::begin()
{
    tcpServer.begin();
    tcpServer.setNoDelay(true);
}

void WebSocketHandler::handle()
{
    acceptClients();
    for (uint8_t idx{0U}; idx < static_cast<uint8_t>(slots.size()); ++idx)
    {
        Slot &slot{slots[idx]};
        if (slot.state == State::Empty)
        {
            continue;
        }
        if (slot.state == State::Handshake)
        {
            pollHandshake(idx);
        }
        if (slot.state == State::Open)
        {
            pollFrames(idx);
        }
        if (slot.isDead())
        {
            closeSlot(idx, slot.state == State::Open);
        }
    }
}

void WebSocketHandler::acceptClients()
{
    while (WiFiClient incoming{tcpServer.accept()})
    {
        incoming.setNoDelay(true);
        Slot *target{nullptr};
        for (uint8_t idx{0U}; idx < static_cast<uint8_t>(slots.size()); ++idx)
        {
            Slot &slot{slots[idx]};
            if (slot.isDead())
            {
                closeSlot(idx, slot.state == State::Open);
            }
            if (slot.state == State::Empty && target == nullptr)
            {
                target = &slot;
            }
        }
        if (target == nullptr)
        {
            for (Slot &slot : slots)
            {
                if (slot.state == State::Handshake)
                {
                    target = &slot;
                    break;
                }
            }
        }
        if (target == nullptr)
        {
            static constexpr std::string_view busy{"HTTP/1.1 503 Service Unavailable\r\nConnection: close\r\n\r\n"};
            incoming.write(busy.data(), busy.size());
            incoming.stop();
            continue;
        }
        target->resetAll();
        target->client = std::move(incoming);
        target->state = State::Handshake;
    }
}

std::span<const uint8_t> WebSocketHandler::asBytes(std::string_view sv)
{
    return {reinterpret_cast<const uint8_t *>(sv.data()), sv.size()};
}

bool WebSocketHandler::binaryAll(std::span<const uint8_t> payload)
{
    bool allSent{true};
    for (Slot &slot : slots)
    {
        if (slot.state == State::Open)
        {
            allSent &= sendFrame(slot, Opcode::Binary, payload, true);
        }
    }
    return allSent;
}

void WebSocketHandler::closeSlot(uint8_t clientId, bool notify)
{
    slots[clientId].resetAll();
    if (notify && disconnectCb != nullptr)
    {
        disconnectCb(clientId);
    }
}

void WebSocketHandler::Slot::expect(FrameStage next, uint8_t bytes)
{
    stage = next;
    scratchNeed = bytes;
    scratchGot = 0U;
}

bool WebSocketHandler::hasClients() { return std::ranges::any_of(slots, &Slot::isOpen); }

constexpr bool WebSocketHandler::iequals(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (size_t i{0U}; i < a.size(); ++i)
    {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i]))
        {
            return false;
        }
    }
    return true;
}

constexpr bool WebSocketHandler::isControl(uint8_t opcode) { return (opcode & controlBit) != 0U; }

bool WebSocketHandler::Slot::isDead()
{
    return state != State::Empty && !client.connected() && client.available() == 0;
}

bool WebSocketHandler::Slot::isOpen() { return state == State::Open && client.connected(); }

std::array<char, 28U> WebSocketHandler::makeAcceptKey(std::string_view clientKey)
{
    static constexpr std::string_view guid{"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"};
    static constexpr std::string_view b64{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};
    br_sha1_context ctx{};
    br_sha1_init(&ctx);
    br_sha1_update(&ctx, clientKey.data(), clientKey.size());
    br_sha1_update(&ctx, guid.data(), guid.size());
    std::array<uint8_t, br_sha1_SIZE> digest{};
    br_sha1_out(&ctx, digest.data());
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

void WebSocketHandler::pollFrames(uint8_t clientId)
{
    Slot &slot{slots[clientId]};
    while (slot.state == State::Open)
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
                sendCloseAndDrop(clientId, closeProtocolError);
                return;
            }
            if (isControl(slot.frameOpcode))
            {
                if (!slot.frameFin || len7 > maxShortLen ||
                    (slot.frameOpcode != Opcode::Close && slot.frameOpcode != Opcode::Ping &&
                     slot.frameOpcode != Opcode::Pong))
                {
                    sendCloseAndDrop(clientId, closeProtocolError);
                    return;
                }
            }
            else if (slot.frameOpcode == Opcode::Continuation)
            {
                if (slot.messageOpcode == 0U)
                {
                    sendCloseAndDrop(clientId, closeProtocolError);
                    return;
                }
            }
            else if (slot.frameOpcode == Opcode::Text || slot.frameOpcode == Opcode::Binary)
            {
                if (slot.messageOpcode != 0U)
                {
                    sendCloseAndDrop(clientId, closeProtocolError);
                    return;
                }
                slot.messageOpcode = slot.frameOpcode;
                slot.messageBuffer.clear();
            }
            else
            {
                sendCloseAndDrop(clientId, closeProtocolError);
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
                sendCloseAndDrop(clientId, closeProtocolError);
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
                const int avail{slot.client.available()};
                if (avail <= 0)
                {
                    return;
                }
                const size_t toRead{std::min(static_cast<size_t>(avail), slot.framePayloadLen - slot.framePayloadRead)};
                const int got{slot.client.read(dst + slot.framePayloadRead, toRead)};
                if (got <= 0)
                {
                    return;
                }
                const size_t n{static_cast<size_t>(got)};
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
                sendCloseAndDrop(clientId, code);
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
                if (messageCb != nullptr)
                {
                    messageCb(clientId, isBinary, slot.messageBuffer);
                }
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

void WebSocketHandler::pollHandshake(uint8_t clientId)
{
    Slot &slot{slots[clientId]};
    while (slot.client.available() > 0)
    {
        const int raw{slot.client.read()};
        if (raw < 0)
        {
            break;
        }
        const char ch{static_cast<char>(raw)};
        if (ch == '\r')
        {
            continue;
        }
        if (ch != '\n')
        {
            if (slot.lineLen < slot.lineBuf.size())
            {
                slot.lineBuf[slot.lineLen++] = ch;
            }
            else
            {
                slot.lineOverflow = true;
            }
            continue;
        }
        const std::string_view line{slot.lineBuf.data(), slot.lineLen};
        const bool overflowed{slot.lineOverflow};
        slot.lineLen = 0U;
        slot.lineOverflow = false;
        if (line.empty())
        {
            if (slot.wsKeyLen == 0U)
            {
                static constexpr std::string_view bad{"HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n"};
                slot.client.write(bad.data(), bad.size());
                closeSlot(clientId, false);
                return;
            }
            const auto acceptKey{makeAcceptKey(std::string_view{slot.wsKey.data(), slot.wsKeyLen})};
            static constexpr std::string_view prefix{"HTTP/1.1 101 Switching Protocols\r\n"
                                                     "Upgrade: websocket\r\n"
                                                     "Connection: Upgrade\r\n"
                                                     "Sec-WebSocket-Accept: "};
            static constexpr std::string_view suffix{"\r\n\r\n"};
            slot.client.write(prefix.data(), prefix.size());
            slot.client.write(acceptKey.data(), acceptKey.size());
            slot.client.write(suffix.data(), suffix.size());
            slot.state = State::Open;
            slot.resetFrameParser();
            if (connectCb != nullptr)
            {
                connectCb(clientId);
            }
            return;
        }
        if (overflowed)
        {
            continue;
        }
        const size_t colon{line.find(':')};
        if (colon != std::string_view::npos && iequals(trim(line.substr(0U, colon)), "Sec-WebSocket-Key"))
        {
            const std::string_view key{trim(line.substr(colon + 1U))};
            if (key.size() <= slot.wsKey.size())
            {
                std::memcpy(slot.wsKey.data(), key.data(), key.size());
                slot.wsKeyLen = static_cast<uint8_t>(key.size());
            }
        }
    }
}

bool WebSocketHandler::readIntoScratch(Slot &slot)
{
    const int avail{slot.client.available()};
    if (avail <= 0)
    {
        return false;
    }
    const size_t toRead{std::min(static_cast<size_t>(avail), static_cast<size_t>(slot.scratchNeed - slot.scratchGot))};
    const int got{slot.client.read(slot.scratch.data() + slot.scratchGot, toRead)};
    if (got > 0)
    {
        slot.scratchGot += static_cast<uint8_t>(got);
    }
    return slot.scratchGot == slot.scratchNeed;
}

void WebSocketHandler::Slot::resetAll()
{
    client.stop();
    *this = {};
}

void WebSocketHandler::Slot::resetFrameParser()
{
    expect(FrameStage::Header, 2U);
    frameFin = false;
    frameOpcode = 0U;
    framePayloadLen = 0U;
    framePayloadRead = 0U;
    frameOffset = 0U;
}

bool WebSocketHandler::sendBinary(uint8_t clientId, std::span<const uint8_t> payload, bool requireSpace)
{
    return sendFrame(slots[clientId], Opcode::Binary, payload, requireSpace);
}

void WebSocketHandler::sendCloseAndDrop(uint8_t clientId, uint16_t statusCode)
{
    const std::array<uint8_t, 2U> payload{
        static_cast<uint8_t>((statusCode >> 8U) & 0xFFU),
        static_cast<uint8_t>(statusCode & 0xFFU),
    };
    static_cast<void>(sendFrame(slots[clientId], Opcode::Close, payload));
    closeSlot(clientId, true);
}

bool WebSocketHandler::sendFrame(Slot &slot, uint8_t opcode, std::span<const uint8_t> payload, bool requireSpace)
{
    if (!slot.isOpen() || payload.size() > 65'535U)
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
    if (requireSpace && static_cast<size_t>(slot.client.availableForWrite()) < headerLen + payload.size())
    {
        return false;
    }
    if (slot.client.write(header.data(), headerLen) != headerLen)
    {
        return false;
    }
    return payload.empty() || slot.client.write(payload.data(), payload.size()) == payload.size();
}

bool WebSocketHandler::sendText(uint8_t clientId, std::string_view payload)
{
    return sendFrame(slots[clientId], Opcode::Text, asBytes(payload));
}

bool WebSocketHandler::textAll(std::string_view payload)
{
    const std::span<const uint8_t> bytes{asBytes(payload)};
    bool allSent{true};
    for (Slot &slot : slots)
    {
        if (slot.state == State::Open)
        {
            allSent &= sendFrame(slot, Opcode::Text, bytes);
        }
    }
    return allSent;
}

constexpr char WebSocketHandler::toLowerAscii(char ch)
{
    return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + ('a' - 'A')) : ch;
}

constexpr std::string_view WebSocketHandler::trim(std::string_view sv)
{
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t'))
    {
        sv.remove_prefix(1U);
    }
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t'))
    {
        sv.remove_suffix(1U);
    }
    return sv;
}
