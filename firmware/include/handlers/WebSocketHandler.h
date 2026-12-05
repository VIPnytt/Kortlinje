#pragma once

#include "modules/HandlerModule.h"

#include <WiFi.h>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

class WebSocketHandler final : public HandlerModule
{
public:
    using ConnectCallback = void (*)(uint8_t clientId);
    using DisconnectCallback = void (*)(uint8_t clientId);
    using MessageCallback = void (*)(uint8_t clientId, bool isBinary, std::span<const uint8_t> payload);

    explicit WebSocketHandler(uint16_t port) : tcpServer{port} {}

    void begin();
    void handle();
    void onConnect(ConnectCallback cb) { connectCb = cb; }
    void onDisconnect(DisconnectCallback cb) { disconnectCb = cb; }
    void onMessage(MessageCallback cb) { messageCb = cb; }

    [[nodiscard]] bool binaryAll(std::span<const uint8_t> payload);
    [[nodiscard]] bool hasClients();
    [[nodiscard]] bool sendBinary(uint8_t clientId, std::span<const uint8_t> payload, bool requireSpace = true);
    [[nodiscard]] bool sendText(uint8_t clientId, std::string_view payload);
    [[nodiscard]] bool textAll(std::string_view payload);

private:
    static constexpr uint8_t finBit{0x80U};
    static constexpr uint8_t rsvMask{0x70U};
    static constexpr uint8_t opcodeMask{0x0FU};
    static constexpr uint8_t controlBit{0x08U};
    static constexpr uint8_t maskBit{0x80U};
    static constexpr uint8_t lenMask{0x7FU};
    static constexpr uint8_t msbBit{0x80U};
    static constexpr uint8_t maxShortLen{125U};
    static constexpr uint8_t extLen16{126U};
    static constexpr uint16_t closeNormal{1'000U};
    static constexpr uint16_t closeProtocolError{1'002U};

    enum class FrameStage : uint8_t
    {
        Header,
        ExtLen,
        Mask,
        Payload,
    };

    enum Opcode : uint8_t
    {
        Continuation = 0x0U,
        Text = 0x1U,
        Binary = 0x2U,
        Close = 0x8U,
        Ping = 0x9U,
        Pong = 0xAU,
    };

    enum class State : uint8_t
    {
        Empty,
        Handshake,
        Open,
    };

    struct Slot
    {
        WiFiClient client{};
        State state{State::Empty};
        FrameStage stage{FrameStage::Header};
        uint8_t lineLen{};
        bool lineOverflow{};
        uint8_t wsKeyLen{};
        uint8_t scratchNeed{2U};
        uint8_t scratchGot{};
        bool frameFin{};
        uint8_t frameOpcode{};
        uint8_t messageOpcode{};
        size_t framePayloadLen{};
        size_t framePayloadRead{};
        size_t frameOffset{};
        std::array<char, 64U> lineBuf{};
        std::array<char, 32U> wsKey{};
        std::array<uint8_t, 8U> scratch{};
        std::array<uint8_t, 4U> maskKey{};
        std::array<uint8_t, 125U> controlBuffer{};
        std::vector<uint8_t> messageBuffer{};

        [[nodiscard]] bool isDead();
        [[nodiscard]] bool isOpen();
        void expect(FrameStage next, uint8_t bytes);
        void resetAll();
        void resetFrameParser();
    };

    WiFiServer tcpServer;

    std::array<Slot, 4U> slots{};

    ConnectCallback connectCb{nullptr};

    DisconnectCallback disconnectCb{nullptr};

    MessageCallback messageCb{nullptr};

    void acceptClients();
    void closeSlot(uint8_t clientId, bool notify);
    void pollFrames(uint8_t clientId);
    void pollHandshake(uint8_t clientId);
    void sendCloseAndDrop(uint8_t clientId, uint16_t statusCode);

    [[nodiscard]] static constexpr bool iequals(std::string_view a, std::string_view b);
    [[nodiscard]] static constexpr bool isControl(uint8_t opcode);
    [[nodiscard]] static bool readIntoScratch(Slot &slot);
    [[nodiscard]] bool sendFrame(Slot &slot, uint8_t opcode, std::span<const uint8_t> payload,
                                 bool requireSpace = false);
    [[nodiscard]] static constexpr char toLowerAscii(char ch);

    [[nodiscard]] static constexpr std::string_view trim(std::string_view sv);

    [[nodiscard]] static std::span<const uint8_t> asBytes(std::string_view sv);

    [[nodiscard]] static std::array<char, 28U> makeAcceptKey(std::string_view clientKey);
};
