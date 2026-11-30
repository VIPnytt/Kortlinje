#pragma once

#include "modules/HandlerModule.h"

#include <WiFi.h>
#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

class WebSocketHandler final : public HandlerModule
{
public:
    static constexpr uint32_t handshakeTimeoutMs{0b1U << 11U};

    static constexpr size_t maxClients{3U};
    static constexpr size_t maxPayloadBytes{0b1U << 6U};

    using ConnectCallback = void (*)(uint8_t clientId);
    using DisconnectCallback = void (*)(uint8_t clientId);
    using MessageCallback = void (*)(uint8_t clientId, bool isBinary, std::span<const uint8_t> payload);

    explicit WebSocketHandler(uint16_t port) : tcpServer{port} {}

    void begin();
    void handle();

    void onConnect(ConnectCallback cb) { connectCb = cb; }
    void onDisconnect(DisconnectCallback cb) { disconnectCb = cb; }
    void onMessage(MessageCallback cb) { messageCb = cb; }

    [[nodiscard]] size_t count();

    [[nodiscard]] bool sendText(uint8_t clientId, std::string_view payload);
    [[nodiscard]] bool sendBinary(uint8_t clientId, std::span<const uint8_t> payload, bool requireSpace = true);
    [[nodiscard]] bool textAll(std::string_view payload);
    [[nodiscard]] bool binaryAll(std::span<const uint8_t> payload);

private:
    enum class State : uint8_t
    {
        Empty,
        Handshake,
        Open,
    };

    enum class FrameStage : uint8_t
    {
        Header,
        ExtLen16,
        ExtLen64,
        Mask,
        Payload,
    };

    struct Slot
    {
        WiFiClient client{};
        State state{State::Empty};
        uint32_t handshakeStartMs{0U};
        std::array<char, 192U> lineBuf{};
        size_t lineLen{0U};
        bool lineOverflow{false};
        bool gotRequestLine{false};
        bool hasUpgrade{false};
        std::array<char, 64U> wsKey{};
        size_t wsKeyLen{0U};
        FrameStage stage{FrameStage::Header};
        std::array<uint8_t, 8U> scratch{};
        uint8_t scratchNeed{2U};
        uint8_t scratchGot{0U};
        bool frameFin{false};
        uint8_t frameOpcode{0U};
        uint64_t framePayloadLen{0ULL};
        uint64_t framePayloadRead{0ULL};
        std::array<uint8_t, 4U> maskKey{};
        uint8_t messageOpcode{0U};
        std::vector<uint8_t> messageBuffer{};
        std::array<uint8_t, 125U> controlBuffer{};

        void resetFrameParser();
        void resetAll();
    };

    WiFiServer tcpServer;

    std::array<Slot, maxClients> slots{};

    ConnectCallback connectCb{nullptr};

    DisconnectCallback disconnectCb{nullptr};

    MessageCallback messageCb{nullptr};

    void acceptClients();
    void pollHandshake(uint8_t clientId);
    void pollFrames(uint8_t clientId);
    void closeSlot(uint8_t clientId, bool notify);
    void sendCloseAndDrop(uint8_t clientId, uint16_t statusCode);

    static constexpr void sha1ProcessBlock(std::array<uint32_t, 5U> &h, const std::array<uint8_t, 64U> &block);

    template <typename ByteT>

    [[nodiscard]] bool sendFrame(Slot &slot, uint8_t opcode, const ByteT *data, size_t len, bool requireSpace);

    [[nodiscard]] static bool readIntoScratch(Slot &slot);
    [[nodiscard]] static constexpr bool iequals(std::string_view a, std::string_view b);
    [[nodiscard]] static constexpr bool icontains(std::string_view haystack, std::string_view needle);

    [[nodiscard]] static constexpr std::string_view trim(std::string_view sv);

    [[nodiscard]] static constexpr std::array<char, 29U> makeAcceptKey(std::string_view clientKey);
};

constexpr void WebSocketHandler::sha1ProcessBlock(std::array<uint32_t, 5U> &h, const std::array<uint8_t, 64U> &block)
{
    std::array<uint32_t, 80U> w{};
    for (size_t i{0U}; i < 16U; ++i)
    {
        w[i] = (static_cast<uint32_t>(block[i * 4U]) << 24U) | (static_cast<uint32_t>(block[i * 4U + 1U]) << 16U) |
               (static_cast<uint32_t>(block[i * 4U + 2U]) << 8U) | static_cast<uint32_t>(block[i * 4U + 3U]);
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

constexpr std::array<char, 29U> WebSocketHandler::makeAcceptKey(std::string_view clientKey)
{
    static constexpr std::string_view guid{"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"};
    std::array<uint32_t, 5U> h{0x67452301U, 0xEFCDAB89U, 0x98BADCFEU, 0x10325476U, 0xC3D2E1F0U};
    std::array<uint8_t, 64U> block{};
    size_t blockLen{0U};
    const uint64_t totalBits{(static_cast<uint64_t>(clientKey.size()) + guid.size()) * 8ULL};
    for (const char ch : clientKey)
    {
        block[blockLen++] = static_cast<uint8_t>(ch);
        if (blockLen == 64U)
        {
            sha1ProcessBlock(h, block);
            blockLen = 0U;
        }
    }
    for (const char ch : guid)
    {
        block[blockLen++] = static_cast<uint8_t>(ch);
        if (blockLen == 64U)
        {
            sha1ProcessBlock(h, block);
            blockLen = 0U;
        }
    }
    block[blockLen++] = 0x80U;
    if (blockLen > 56U)
    {
        while (blockLen < 64U)
        {
            block[blockLen++] = 0U;
        }
        sha1ProcessBlock(h, block);
        blockLen = 0U;
    }
    while (blockLen < 56U)
    {
        block[blockLen++] = 0U;
    }
    for (size_t i{0U}; i < 8U; ++i)
    {
        block[56U + i] = static_cast<uint8_t>((totalBits >> ((7U - i) * 8U)) & 0xFFULL);
    }
    sha1ProcessBlock(h, block);
    std::array<uint8_t, 20U> digest{};
    for (size_t i{0U}; i < 5U; ++i)
    {
        digest[i * 4U] = static_cast<uint8_t>((h[i] >> 24U) & 0xFFU);
        digest[i * 4U + 1U] = static_cast<uint8_t>((h[i] >> 16U) & 0xFFU);
        digest[i * 4U + 2U] = static_cast<uint8_t>((h[i] >> 8U) & 0xFFU);
        digest[i * 4U + 3U] = static_cast<uint8_t>(h[i] & 0xFFU);
    }
    static constexpr std::string_view b64{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};
    std::array<char, 29U> out{};
    size_t outIdx{0U};
    for (size_t i{0U}; i < 18U; i += 3U)
    {
        const uint32_t v{(static_cast<uint32_t>(digest[i]) << 16U) | (static_cast<uint32_t>(digest[i + 1U]) << 8U) |
                         static_cast<uint32_t>(digest[i + 2U])};
        out[outIdx++] = b64[(v >> 18U) & 0x3FU];
        out[outIdx++] = b64[(v >> 12U) & 0x3FU];
        out[outIdx++] = b64[(v >> 6U) & 0x3FU];
        out[outIdx++] = b64[v & 0x3FU];
    }
    const uint32_t tail{(static_cast<uint32_t>(digest[18U]) << 16U) | (static_cast<uint32_t>(digest[19U]) << 8U)};
    out[outIdx++] = b64[(tail >> 18U) & 0x3FU];
    out[outIdx++] = b64[(tail >> 12U) & 0x3FU];
    out[outIdx++] = b64[(tail >> 6U) & 0x3FU];
    out[outIdx++] = '=';
    out[outIdx] = '\0';
    return out;
}
