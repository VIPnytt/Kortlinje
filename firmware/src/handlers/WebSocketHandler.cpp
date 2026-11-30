#include "handlers/WebSocketHandler.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace
{
constexpr char toLowerAscii(char ch) { return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + ('a' - 'A')) : ch; }
} // namespace

void WebSocketHandler::begin()
{
    tcpServer.begin();
    tcpServer.setNoDelay(true);
}

void WebSocketHandler::handle()
{
    acceptClients();
    for (uint8_t idx{0U}; idx < static_cast<uint8_t>(maxClients); ++idx)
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
        if (slot.state != State::Empty && !slot.client.connected() && slot.client.available() == 0)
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
        for (uint8_t idx{0U}; idx < static_cast<uint8_t>(maxClients); ++idx)
        {
            if (slots[idx].state != State::Empty && !slots[idx].client.connected() &&
                slots[idx].client.available() == 0)
            {
                closeSlot(idx, slots[idx].state == State::Open);
            }
        }
        Slot *freeSlot{nullptr};
        for (Slot &slot : slots)
        {
            if (slot.state == State::Empty)
            {
                freeSlot = &slot;
                break;
            }
        }
        if (freeSlot == nullptr)
        {
            static constexpr std::string_view busy{"HTTP/1.1 503 Service Unavailable\r\nConnection: close\r\n\r\n"};
            incoming.write(busy.data(), busy.size());
            incoming.stop();
            continue;
        }
        freeSlot->resetAll();
        freeSlot->client = std::move(incoming);
        freeSlot->state = State::Handshake;
        freeSlot->handshakeStartMs = millis();
    }
}

bool WebSocketHandler::binaryAll(std::span<const uint8_t> payload)
{
    bool allSent{true};
    for (Slot &slot : slots)
    {
        if (slot.state == State::Open)
        {
            allSent &= sendFrame(slot, 0x2U, payload.data(), payload.size(), true);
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

size_t WebSocketHandler::count()
{
    size_t openCount{0U};
    for (Slot &slot : slots)
    {
        if (slot.state == State::Open && slot.client.connected())
        {
            ++openCount;
        }
    }
    return openCount;
}

constexpr bool WebSocketHandler::icontains(std::string_view haystack, std::string_view needle)
{
    if (needle.empty() || needle.size() > haystack.size())
    {
        return false;
    }
    for (size_t i{0U}; i + needle.size() <= haystack.size(); ++i)
    {
        if (iequals(haystack.substr(i, needle.size()), needle))
        {
            return true;
        }
    }
    return false;
}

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
            slot.frameFin = (b0 & 0x80U) != 0U;
            slot.frameOpcode = b0 & 0xFU;
            const bool masked{(b1 & 0x80U) != 0U};
            const uint8_t len7{static_cast<uint8_t>(b1 & 0x7FU)};
            if ((b0 & 0x70U) != 0U || !masked)
            {
                sendCloseAndDrop(clientId, 1'002U);
                return;
            }
            const bool isControl{(slot.frameOpcode & 0x8U) != 0U};
            if (isControl)
            {
                if (!slot.frameFin || len7 > 125U ||
                    (slot.frameOpcode != 0x8U && slot.frameOpcode != 0x9U && slot.frameOpcode != 0xAU))
                {
                    sendCloseAndDrop(clientId, 1'002U);
                    return;
                }
            }
            else
            {
                if (slot.frameOpcode == 0U)
                {
                    if (slot.messageOpcode == 0U)
                    {
                        sendCloseAndDrop(clientId, 1'002U);
                        return;
                    }
                }
                else if (slot.frameOpcode == 0x1U || slot.frameOpcode == 0x2U)
                {
                    if (slot.messageOpcode != 0U)
                    {
                        sendCloseAndDrop(clientId, 1'002U);
                        return;
                    }
                    slot.messageOpcode = slot.frameOpcode;
                    slot.messageBuffer.clear();
                }
                else
                {
                    sendCloseAndDrop(clientId, 1'002U);
                    return;
                }
            }
            if (len7 < 126U)
            {
                slot.framePayloadLen = len7;
                slot.stage = FrameStage::Mask;
                slot.scratchNeed = 4U;
                slot.scratchGot = 0U;
            }
            else if (len7 == 126U)
            {
                slot.stage = FrameStage::ExtLen16;
                slot.scratchNeed = 2U;
                slot.scratchGot = 0U;
            }
            else
            {
                slot.stage = FrameStage::ExtLen64;
                slot.scratchNeed = 8U;
                slot.scratchGot = 0U;
            }
        }
        break;
        case FrameStage::ExtLen16:
            if (!readIntoScratch(slot))
            {
                return;
            }
            slot.framePayloadLen = (static_cast<uint64_t>(slot.scratch[0U]) << 8U) | slot.scratch[1U];
            slot.stage = FrameStage::Mask;
            slot.scratchNeed = 4U;
            slot.scratchGot = 0U;
            break;
        case FrameStage::ExtLen64:
        {
            if (!readIntoScratch(slot))
            {
                return;
            }
            if ((slot.scratch[0U] & 0x80U) != 0U)
            {
                sendCloseAndDrop(clientId, 1'002U);
                return;
            }
            uint64_t len64{0ULL};
            for (size_t i{0U}; i < 8U; ++i)
            {
                len64 = (len64 << 8U) | slot.scratch[i];
            }
            slot.framePayloadLen = len64;
            slot.stage = FrameStage::Mask;
            slot.scratchNeed = 4U;
            slot.scratchGot = 0U;
        }
        break;
        case FrameStage::Mask:
            if (!readIntoScratch(slot))
            {
                return;
            }
            std::memcpy(slot.maskKey.data(), slot.scratch.data(), 4U);
            if ((slot.frameOpcode & 0x8U) == 0U)
            {
                if (slot.framePayloadLen > maxPayloadBytes ||
                    slot.messageBuffer.size() + static_cast<size_t>(slot.framePayloadLen) > maxPayloadBytes)
                {
                    sendCloseAndDrop(clientId, 1'009U);
                    return;
                }
                if (slot.framePayloadLen != 0ULL)
                {
                    slot.messageBuffer.reserve(slot.messageBuffer.size() + static_cast<size_t>(slot.framePayloadLen));
                }
            }
            slot.framePayloadRead = 0ULL;
            slot.stage = FrameStage::Payload;
            break;
        case FrameStage::Payload:
        {
            while (slot.framePayloadRead < slot.framePayloadLen)
            {
                const int avail{slot.client.available()};
                if (avail <= 0)
                {
                    return;
                }
                std::array<uint8_t, 256U> chunk{};
                const uint64_t remaining{slot.framePayloadLen - slot.framePayloadRead};
                const size_t toRead{static_cast<size_t>(
                    std::min<uint64_t>(static_cast<uint64_t>(avail), std::min<uint64_t>(remaining, chunk.size())))};
                const int got{slot.client.read(chunk.data(), toRead)};
                if (got <= 0)
                {
                    return;
                }
                const size_t n{static_cast<size_t>(got)};
                for (size_t i{0U}; i < n; ++i)
                {
                    chunk[i] ^= slot.maskKey[(slot.framePayloadRead + i) & 3U];
                }
                if ((slot.frameOpcode & 0x8U) != 0U)
                {
                    std::memcpy(
                        slot.controlBuffer.data() + static_cast<size_t>(slot.framePayloadRead), chunk.data(), n);
                }
                else
                {
                    slot.messageBuffer.insert(slot.messageBuffer.end(), chunk.begin(), chunk.begin() + n);
                }
                slot.framePayloadRead += n;
            }
            const uint8_t opcode{slot.frameOpcode};
            const bool fin{slot.frameFin};
            const size_t controlLen{static_cast<size_t>(slot.framePayloadLen)};
            slot.resetFrameParser();
            if (opcode == 0x8U)
            {
                const uint16_t code{controlLen >= 2U
                                        ? static_cast<uint16_t>((static_cast<uint16_t>(slot.controlBuffer[0U]) << 8U) |
                                                                slot.controlBuffer[1U])
                                        : static_cast<uint16_t>(1'000U)};
                sendCloseAndDrop(clientId, code);
                return;
            }
            if (opcode == 0x9U)
            {
                static_cast<void>(sendFrame(slot, 0xAU, slot.controlBuffer.data(), controlLen, false));
            }
            else if (fin && opcode != 0xAU)
            {
                const bool isBinary{slot.messageOpcode == 0x2U};
                slot.messageOpcode = 0U;
                if (messageCb != nullptr)
                {
                    messageCb(clientId, isBinary, std::span<const uint8_t>{slot.messageBuffer});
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
    if (millis() - slot.handshakeStartMs > handshakeTimeoutMs)
    {
        closeSlot(clientId, false);
        return;
    }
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
            if (!slot.gotRequestLine || !slot.hasUpgrade || slot.wsKeyLen == 0U)
            {
                static constexpr std::string_view bad{"HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n"};
                slot.client.write(bad.data(), bad.size());
                closeSlot(clientId, false);
                return;
            }
            static_assert(std::string_view{makeAcceptKey("dGhlIHNhbXBsZSBub25jZQ==").data(), 28U} ==
                          "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");
            const std::array<char, 29U> acceptKey{makeAcceptKey(std::string_view{slot.wsKey.data(), slot.wsKeyLen})};
            static constexpr std::string_view prefix{"HTTP/1.1 101 Switching Protocols\r\n"
                                                     "Upgrade: websocket\r\n"
                                                     "Connection: Upgrade\r\n"
                                                     "Sec-WebSocket-Accept: "};
            static constexpr std::string_view suffix{"\r\n\r\n"};
            slot.client.write(prefix.data(), prefix.size());
            slot.client.write(acceptKey.data(), 28U);
            slot.client.write(suffix.data(), suffix.size());
            slot.state = State::Open;
            slot.resetFrameParser();
            if (connectCb != nullptr)
            {
                connectCb(clientId);
            }
            return;
        }
        if (!slot.gotRequestLine)
        {
            slot.gotRequestLine = !overflowed && line.starts_with("GET ");
            continue;
        }
        if (overflowed)
        {
            continue;
        }
        const size_t colon{line.find(':')};
        if (colon == std::string_view::npos)
        {
            continue;
        }
        const std::string_view headerName{trim(line.substr(0U, colon))};
        const std::string_view headerValue{trim(line.substr(colon + 1U))};
        if (iequals(headerName, "Sec-WebSocket-Key") && headerValue.size() <= slot.wsKey.size())
        {
            std::memcpy(slot.wsKey.data(), headerValue.data(), headerValue.size());
            slot.wsKeyLen = headerValue.size();
        }
        else if (iequals(headerName, "Upgrade") && icontains(headerValue, "websocket"))
        {
            slot.hasUpgrade = true;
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
    const size_t need{static_cast<size_t>(slot.scratchNeed - slot.scratchGot)};
    const size_t toRead{std::min(static_cast<size_t>(avail), need)};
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
    state = State::Empty;
    handshakeStartMs = 0U;
    lineLen = 0U;
    lineOverflow = false;
    gotRequestLine = false;
    hasUpgrade = false;
    wsKeyLen = 0U;
    messageOpcode = 0U;
    messageBuffer.clear();
    messageBuffer.shrink_to_fit();
    resetFrameParser();
}

void WebSocketHandler::Slot::resetFrameParser()
{
    stage = FrameStage::Header;
    scratchNeed = 2U;
    scratchGot = 0U;
    frameFin = false;
    frameOpcode = 0U;
    framePayloadLen = 0ULL;
    framePayloadRead = 0ULL;
}

bool WebSocketHandler::sendBinary(uint8_t clientId, std::span<const uint8_t> payload, bool requireSpace)
{
    if (clientId >= maxClients)
    {
        return false;
    }
    return sendFrame(slots[clientId], 0x2U, payload.data(), payload.size(), requireSpace);
}

void WebSocketHandler::sendCloseAndDrop(uint8_t clientId, uint16_t statusCode)
{
    const std::array<uint8_t, 2U> payload{
        static_cast<uint8_t>((statusCode >> 8U) & 0xFFU),
        static_cast<uint8_t>(statusCode & 0xFFU),
    };
    static_cast<void>(sendFrame(slots[clientId], 0x8U, payload.data(), payload.size(), false));
    closeSlot(clientId, true);
}

template <typename ByteT>
bool WebSocketHandler::sendFrame(Slot &slot, uint8_t opcode, const ByteT *data, size_t len, bool requireSpace)
{
    if (slot.state != State::Open || !slot.client.connected())
    {
        return false;
    }
    std::array<uint8_t, 4U> header{};
    size_t headerLen{0U};
    header[0U] = static_cast<uint8_t>(0x80U | (opcode & 0xFU));
    if (len <= 125U)
    {
        header[1U] = static_cast<uint8_t>(len);
        headerLen = 2U;
    }
    else if (len <= 65'535U)
    {
        header[1U] = 126U;
        header[2U] = static_cast<uint8_t>((len >> 8U) & 0xFFU);
        header[3U] = static_cast<uint8_t>(len & 0xFFU);
        headerLen = 4U;
    }
    else
    {
        return false;
    }
    if (requireSpace && static_cast<size_t>(slot.client.availableForWrite()) < headerLen + len)
    {
        return false;
    }
    if (slot.client.write(header.data(), headerLen) != headerLen)
    {
        return false;
    }
    if (len != 0U && slot.client.write(data, len) != len)
    {
        return false;
    }
    return true;
}

bool WebSocketHandler::sendText(uint8_t clientId, std::string_view payload)
{
    if (clientId >= maxClients)
    {
        return false;
    }
    return sendFrame(slots[clientId], 0x1U, payload.data(), payload.size(), false);
}

bool WebSocketHandler::textAll(std::string_view payload)
{
    bool allSent{true};
    for (Slot &slot : slots)
    {
        if (slot.state == State::Open)
        {
            allSent &= sendFrame(slot, 0x1U, payload.data(), payload.size(), false);
        }
    }
    return allSent;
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
