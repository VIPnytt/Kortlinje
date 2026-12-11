#pragma once

#include "modules/ExtensionModule.h"
#include "services/WebServerService.h"

#include <ArduinoJson.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <pico/time.h>
#include <span>
#include <string_view>
#include <vector>

class WebSocketExtension final : public ExtensionModule
{
private:
    static constexpr uint8_t controlBit{0x08U};
    static constexpr uint8_t extLen16{126U};
    static constexpr uint8_t finBit{0x80U};
    static constexpr uint8_t lenMask{0x7FU};
    static constexpr uint8_t maskBit{0x80U};
    static constexpr uint8_t maxShortLen{125U};
    static constexpr uint8_t msbBit{0x80U};
    static constexpr uint8_t opcodeMask{0x0FU};
    static constexpr uint8_t rsvMask{0x70U};

    static constexpr uint16_t closeNormal{1'000U};
    static constexpr uint16_t closeProtocolError{1'002U};
    static constexpr uint16_t closeMessageTooBig{1'009U};

    static constexpr size_t maxPayloadSize{4'096U};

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

    struct Slot
    {
        WebServerService::RawSocket socket{};
        bool active{false};
        bool frameFin{false};
        FrameStage stage{FrameStage::Header};
        uint8_t scratchNeed{2U};
        uint8_t scratchGot{0U};
        uint8_t frameOpcode{0U};
        uint8_t messageOpcode{0U};
        size_t framePayloadLen{0U};
        size_t framePayloadRead{0U};
        size_t frameOffset{0U};
        std::array<uint8_t, 8U> scratch{};
        std::array<uint8_t, 4U> maskKey{};
        std::array<uint8_t, 125U> controlBuffer{};
        std::vector<uint8_t> messageBuffer{};

        void expect(FrameStage next, uint8_t bytes);
        void resetAll();
        void resetFrameParser();

        [[nodiscard]] bool isDead() const;
        [[nodiscard]] bool isOpen() const;
    };

    volatile bool pending{true};

    static inline uint64_t interval{0b1ULL << 15U};

    static std::array<Slot, 0b1U << 2U> slots;

    static void onConnect(Slot &slot);
    static void onGet(WebServerService::Request &request);
    static void onMessage(bool isBinary, std::span<const uint8_t> payload);
    static void onTcpErr(void *arg, err_t err);
    static void pollFrames(Slot &slot);
    static void sendCloseAndDrop(Slot &slot, uint16_t statusCode);

    [[nodiscard]] static constexpr bool isControl(uint8_t opcode);

    [[nodiscard]] static bool binaryAll(std::span<const uint8_t> payload);
    [[nodiscard]] static bool hasClients();
    [[nodiscard]] static bool readIntoScratch(Slot &slot);
    [[nodiscard]] static bool sendFrame(Slot &slot, uint8_t opcode, std::span<const uint8_t> payload);
    [[nodiscard]] static bool textAll(std::string_view payload);

    [[nodiscard]] static int64_t onAlarm(alarm_id_t id, void *user_data);

    [[nodiscard]] static size_t readSocket(Slot &slot, std::span<uint8_t> dst);

    [[nodiscard]] static err_t onTcpRecv(void *arg, tcp_pcb *tpcb, pbuf *p, err_t err);

    [[nodiscard]] static constexpr std::array<char, 28U> makeAcceptKey(std::string_view clientKey);

    [[nodiscard]] static std::span<const uint8_t> asBytes(std::string_view sv);

public:
    static constexpr std::string_view name{"WebSocket"};

    explicit WebSocketExtension() : ExtensionModule(name) {}

    static inline bool render{false};

    void begin() override;
    void handle() override;
    void onTransmit(JsonObjectConst payload, std::string_view source) override;
};
