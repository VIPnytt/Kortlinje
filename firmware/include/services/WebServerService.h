#pragma once

#include "modules/ServiceModule.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <lwip/tcp.h>
#include <pico/time.h>
#include <span>
#include <string>
#include <string_view>

class WebServerService final : public ServiceModule
{
private:
    struct Slot;

public:
    struct RawSocket
    {
        tcp_pcb *pcb;
        pbuf *rxHead;
        uint16_t rxOffset;
        bool peerClosed;
    };

    enum class Method : uint8_t
    {
        Get,
        Head,
        Patch,
        Post,
        Put,
        Unknown,
    };

    enum class Status : uint16_t
    {
        Ok = 200U,
        NoContent = 204U,
        Found = 302U,
        NotModified = 304U,
        BadRequest = 400U,
        NotFound = 404U,
        MethodNotAllowed = 405U,
        LengthRequired = 411U,
        UriTooLong = 414U,
        InternalServerError = 500U,
        ServiceUnavailable = 503U,
        InsufficientStorage = 507U,
    };

    class Request final
    {
        friend class WebServerService;

    private:
        Slot &slot;
        std::string_view routeArg;

        explicit Request(Slot &slot, std::string_view arg) : slot{slot}, routeArg{arg} {}

    public:
        Request(const Request &) = delete;
        Request &operator=(const Request &) = delete;

        [[nodiscard]] Method method() const;

        [[nodiscard]] std::string_view path() const;
        [[nodiscard]] std::string_view arg() const;
        [[nodiscard]] std::string_view body() const;
        [[nodiscard]] std::string_view contentType() const;
        [[nodiscard]] std::string_view ifNoneMatch() const;
        [[nodiscard]] std::string_view webSocketKey() const;

        [[nodiscard]] size_t contentLength() const;
        [[nodiscard]] size_t read(std::span<uint8_t> dst);

        [[nodiscard]] bool connected() const;
        [[nodiscard]] bool hasContentLength() const;
        [[nodiscard]] bool expectContinue() const;
        [[nodiscard]] bool isWebSocketUpgrade() const;
        [[nodiscard]] bool takeSocket(RawSocket &dst, void *arg, tcp_recv_fn recvFn, tcp_err_fn errFn);

        void addHeader(std::string_view key, std::string_view value);
        void close();
        void sendContinue();
        void send(Status status);
        void send(Status status, std::string_view contentType, std::string_view body);
        void sendStatic(Status status, std::string_view contentType, std::span<const char> body);
    };

    using RouteHandler = void (*)(Request &request);

    static constexpr std::string_view name{"Web server"};

    static constexpr std::array<char, 11U> etag(std::span<const char> data)
    {
        uint32_t hash{2'166'136'261UL};
        for (const char byte : data)
        {
            hash ^= static_cast<uint8_t>(byte);
            hash *= 16'777'619UL;
        }
        std::array<char, 11U> out{{'"', '0', '0', '0', '0', '0', '0', '0', '0', '"', '\0'}};
        for (size_t idx{1U}; idx < 9U; ++idx)
        {
            const uint8_t nibble{static_cast<uint8_t>((hash >> ((8U - idx) * 4U)) & 0xFU)};
            out[idx] = static_cast<char>(nibble < 10U ? ('0' + nibble) : ('A' + (nibble - 10U)));
        }
        return out;
    }

    explicit WebServerService() : ServiceModule(name) {}

    void begin();
    void handle();

    static void on(Method method, std::string_view path, RouteHandler handler, bool prefix = false);
    static void onStream(Method method, std::string_view path, RouteHandler handler, bool prefix = false);

private:
    static constexpr size_t maxPathLen{0b1U << 6U};
    static constexpr size_t maxReadPerTick{0b1U << 10U};

    static constexpr uint64_t bodyTimeoutUs{0b1ULL << 22U};
    static constexpr uint64_t headerTimeoutUs{0b1ULL << 22U};
    static constexpr uint64_t sendTimeoutUs{0b1ULL << 23U};

    enum class State : uint8_t
    {
        Empty,
        RequestLine,
        Headers,
        Body,
        Sending,
    };

    struct Route
    {
        Method method{Method::Unknown};
        std::string_view path{};
        RouteHandler handler{nullptr};
        bool prefix{false};
        bool stream{false};
    };

    struct Slot
    {
        RawSocket socket{};
        State state{State::Empty};
        Method method{Method::Unknown};
        uint8_t lineLen{0U};
        uint8_t pathLen{0U};
        uint8_t contentTypeLen{0U};
        uint8_t ifNoneMatchLen{0U};
        uint8_t webSocketKeyLen{0U};
        size_t headerBytes{0U};
        size_t contentLength{0U};
        size_t txOffset{0U};
        size_t txFlashOffset{0U};
        bool lineOverflow{false};
        bool hasContentLength{false};
        bool expectContinue{false};
        bool chunked{false};
        bool webSocketUpgrade{false};
        bool responded{false};
        bool taken{false};
        absolute_time_t deadline{};
        const Route *matchedRoute{nullptr};
        std::array<char, 0b1U << 7U> lineBuf{};
        std::array<char, maxPathLen> pathBuf{};
        std::array<char, 0b1U << 6U> contentTypeBuf{};
        std::array<char, 0b1U << 5U> ifNoneMatchBuf{};
        std::array<char, 0b1U << 5U> webSocketKeyBuf{};
        std::string body{};
        std::string extraHeaders{};
        std::string txBuffer{};
        std::span<const char> txFlash{};

        void reset();
    };

    static inline tcp_pcb *listener{nullptr};

    static std::array<Slot, 0b1U << 3U> slots;
    static std::array<Route, 0b1U << 4U> routes;

    static inline size_t routeCount{0U};

    static void closeSlot(Slot &slot);
    static void dispatchRoute(Slot &slot, const Route &route);
    static void finishDispatch(Slot &slot);
    static void onErr(void *arg, err_t err);
    static void onGetCss(Request &request);
    static void onGetJavascript(Request &request);
    static void onGetRest(Request &request);
    static void onGetSvg(Request &request);
    static void onHeadersComplete(Slot &slot);
    static void onHtml(Request &request);
    static void onNotFound(Request &request);
    static void onPatchRest(Request &request);
    static void pollBody(Slot &slot);
    static void pollHead(Slot &slot);
    static void pollSlot(Slot &slot);
    static void registerRoute(Method method, std::string_view path, RouteHandler handler, bool prefix, bool stream);
    static void sendError(Slot &slot, Status status);
    static void serveAsset(Request &request, std::span<const char> content, std::string_view mimeType,
                           const std::array<char, 11U> &etag, bool corsHead = false);
    static void writeHead(Slot &slot, Status status, std::string_view contentType, size_t bodySize, bool includeLength);
    static void writePending(Slot &slot);

    [[nodiscard]] static bool iequals(std::string_view a, std::string_view b);
    [[nodiscard]] static bool isSendComplete(const Slot &slot);
    [[nodiscard]] static bool isSlotConnected(const Slot &slot);
    [[nodiscard]] static bool istartsWith(std::string_view value, std::string_view prefix);
    [[nodiscard]] static bool parseHeader(Slot &slot, std::string_view line);
    [[nodiscard]] static bool parseRequestLine(Slot &slot, std::string_view line);

    [[nodiscard]] static int8_t hexNibble(char ch);

    [[nodiscard]] static size_t readSlot(Slot &slot, std::span<uint8_t> dst);

    [[nodiscard]] static char toLowerAscii(char ch);

    [[nodiscard]] static err_t onAccept(void *arg, tcp_pcb *newPcb, err_t err);
    [[nodiscard]] static err_t onRecv(void *arg, tcp_pcb *tpcb, pbuf *p, err_t err);

    [[nodiscard]] static std::string_view statusText(Status status);
    [[nodiscard]] static std::string_view trim(std::string_view sv);

    [[nodiscard]] static Method parseMethod(std::string_view token);

    [[nodiscard]] static Status decodePath(std::string_view raw, std::array<char, maxPathLen> &out, uint8_t &outLen);
};
