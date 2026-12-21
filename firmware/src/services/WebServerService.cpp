#include "services/WebServerService.h"

#include "handlers/EmbedHandler.h"
#include "services/ConnectivityService.h"
#include "services/DeviceService.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <format>
#include <pico/cyw43_arch.h>
#include <string>

std::array<WebServerService::Route, 0b1U << 4U> WebServerService::routes{};

std::array<WebServerService::Slot, 0b1U << 3U> WebServerService::slots{};

void WebServerService::begin()
{
    on(Method::Get, "/", &onHtml);
    on(Method::Head, "/", &onHtml);
    on(Method::Get, "/favicon.svg", &onGetSvg);
    on(Method::Get, "/index.css", &onGetCss);
    on(Method::Get, "/index.js", &onGetJavascript);
    on(Method::Get, "/rest/", &onGetRest, true);
    on(Method::Patch, "/rest/", &onPatchRest, true);
    cyw43_arch_lwip_begin();
    if (tcp_pcb *const pcb{tcp_new_ip_type(lwip_ip_addr_type::IPADDR_TYPE_V4)})
    {
        if (tcp_bind(pcb, IP_ADDR_ANY, 80U) == err_enum_t::ERR_OK)
        {
            listener = tcp_listen_with_backlog(pcb, static_cast<uint8_t>(slots.size()));
            if (listener != nullptr)
            {
                tcp_accept(listener, &onAccept);
            }
            else
            {
                static_cast<void>(tcp_close(pcb));
            }
        }
        else
        {
            static_cast<void>(tcp_close(pcb));
        }
    }
    cyw43_arch_lwip_end();
}

void WebServerService::handle()
{
    for (Slot &slot : slots)
    {
        cyw43_arch_lwip_begin();
        const State state{slot.state};
        cyw43_arch_lwip_end();
        if (state != State::Empty)
        {
            pollSlot(slot);
        }
    }
}

void WebServerService::closeSlot(Slot &slot)
{
    cyw43_arch_lwip_begin();
    if (slot.socket.pcb != nullptr)
    {
        tcp_pcb *const pcb{slot.socket.pcb};
        slot.socket.pcb = nullptr;
        tcp_arg(pcb, nullptr);
        tcp_recv(pcb, nullptr);
        tcp_err(pcb, nullptr);
        if (tcp_close(pcb) != err_enum_t::ERR_OK)
        {
            tcp_abort(pcb);
        }
    }
    if (slot.socket.rxHead != nullptr)
    {
        pbuf_free(slot.socket.rxHead);
        slot.socket.rxHead = nullptr;
    }
    slot.socket.rxOffset = 0U;
    slot.socket.peerClosed = false;
    cyw43_arch_lwip_end();
    slot.reset();
    cyw43_arch_lwip_begin();
    slot.state = State::Empty;
    cyw43_arch_lwip_end();
}

WebServerService::Status WebServerService::decodePath(std::string_view raw, std::array<char, maxPathLen> &out,
                                                      uint8_t &outLen)
{
    if (raw.empty() || raw.front() != '/')
    {
        return Status::BadRequest;
    }
    size_t len{0U};
    for (size_t idx{0U}; idx < raw.size(); ++idx)
    {
        char ch{raw[idx]};
        if (ch == '%')
        {
            if (idx + 2U >= raw.size())
            {
                return Status::BadRequest;
            }
            const int8_t hi{hexNibble(raw[idx + 1U])};
            const int8_t lo{hexNibble(raw[idx + 2U])};
            if (hi < 0 || lo < 0)
            {
                return Status::BadRequest;
            }
            ch = static_cast<char>((hi << 4) | lo);
            if (ch == '\0')
            {
                return Status::BadRequest;
            }
            idx += 2U;
        }
        if (len >= out.size())
        {
            return Status::UriTooLong;
        }
        out[len] = ch;
        ++len;
    }
    outLen = static_cast<uint8_t>(len);
    return Status::Ok;
}

void WebServerService::dispatchRoute(Slot &slot, const Route &route)
{
    const std::string_view path{slot.pathBuf.data(), slot.pathLen};
    const std::string_view arg{route.prefix ? path.substr(route.path.size()) : std::string_view{}};
    Request request{slot, arg};
    route.handler(request);
    finishDispatch(slot);
}

void WebServerService::finishDispatch(Slot &slot)
{
    if (slot.taken)
    {
        slot.reset();
        cyw43_arch_lwip_begin();
        slot.state = State::Empty;
        cyw43_arch_lwip_end();
        return;
    }
    if (!slot.responded || isSendComplete(slot))
    {
        closeSlot(slot);
    }
}

int8_t WebServerService::hexNibble(char ch)
{
    if (ch >= '0' && ch <= '9')
    {
        return static_cast<int8_t>(ch - '0');
    }
    if (ch >= 'a' && ch <= 'f')
    {
        return static_cast<int8_t>(ch - 'a' + 10);
    }
    if (ch >= 'A' && ch <= 'F')
    {
        return static_cast<int8_t>(ch - 'A' + 10);
    }
    return -1;
}

bool WebServerService::iequals(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (size_t idx{0U}; idx < a.size(); ++idx)
    {
        if (toLowerAscii(a[idx]) != toLowerAscii(b[idx]))
        {
            return false;
        }
    }
    return true;
}

bool WebServerService::isSendComplete(const Slot &slot)
{
    return slot.txOffset >= slot.txBuffer.size() && slot.txFlashOffset >= slot.txFlash.size();
}

bool WebServerService::isSlotConnected(const Slot &slot)
{
    cyw43_arch_lwip_begin();
    const bool ok{slot.socket.pcb != nullptr && !slot.socket.peerClosed};
    cyw43_arch_lwip_end();
    return ok;
}

bool WebServerService::istartsWith(std::string_view value, std::string_view prefix)
{
    if (value.size() < prefix.size())
    {
        return false;
    }
    for (size_t idx{0U}; idx < prefix.size(); ++idx)
    {
        if (toLowerAscii(value[idx]) != toLowerAscii(prefix[idx]))
        {
            return false;
        }
    }
    return true;
}

void WebServerService::on(Method method, std::string_view path, RouteHandler handler, bool prefix)
{
    registerRoute(method, path, handler, prefix, false);
}

err_t WebServerService::onAccept(void *arg, tcp_pcb *newPcb, err_t err)
{
    static_cast<void>(arg);
    if (err != err_enum_t::ERR_OK || newPcb == nullptr)
    {
        return err_enum_t::ERR_VAL;
    }
    if (listener != nullptr)
    {
        tcp_accepted(listener);
    }
    for (Slot &slot : slots)
    {
        if (slot.state == State::Empty)
        {
            slot.socket.pcb = newPcb;
            slot.socket.rxHead = nullptr;
            slot.socket.rxOffset = 0U;
            slot.socket.peerClosed = false;
            slot.deadline = make_timeout_time_us(headerTimeoutUs);
            slot.state = State::RequestLine;
            tcp_nagle_disable(newPcb);
            tcp_arg(newPcb, &slot);
            tcp_recv(newPcb, &onRecv);
            tcp_err(newPcb, &onErr);
            return err_enum_t::ERR_OK;
        }
    }
    static constexpr std::string_view busy{"HTTP/1.1 503 Service Unavailable\r\n"
                                           "Content-Length: 0\r\n"
                                           "Connection: close\r\n"
                                           "\r\n"};
    static_cast<void>(tcp_write(newPcb, busy.data(), static_cast<uint16_t>(busy.size()), 0U));
    static_cast<void>(tcp_output(newPcb));
    if (tcp_close(newPcb) != err_enum_t::ERR_OK)
    {
        tcp_abort(newPcb);
        return err_enum_t::ERR_ABRT;
    }
    return err_enum_t::ERR_OK;
}

void WebServerService::onErr(void *arg, err_t err)
{
    static_cast<void>(err);
    if (auto *const slot{static_cast<Slot *>(arg)}; slot != nullptr)
    {
        slot->socket.pcb = nullptr;
        slot->socket.peerClosed = true;
    }
}

void WebServerService::onGetCss(Request &request)
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/index.css.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(request, content, "text/css", etag);
}

void WebServerService::onGetJavascript(Request &request)
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/index.js.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(request, content, "text/javascript", etag);
}

void WebServerService::onGetRest(Request &request)
{
    const std::string_view module{request.arg()};
    const JsonObjectConst transmits{DeviceService::getTransmits()};
    const JsonVariantConst target{module.empty() ? JsonVariantConst{transmits} : transmits[module]};
    if (!target.isNull())
    {
        std::string body{};
        body.reserve(measureJson(target));
        serializeJson(target, body);
        request.send(Status::Ok, "application/json", body);
    }
    else
    {
        request.send(Status::NoContent);
    }
}

void WebServerService::onGetSvg(Request &request)
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/favicon.svg.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(request, content, "image/svg+xml", etag);
}

void WebServerService::onHeadersComplete(Slot &slot)
{
    const std::string_view path{slot.pathBuf.data(), slot.pathLen};
    const Route *exactMatch{nullptr};
    const Route *prefixMatch{nullptr};
    bool pathMatched{false};
    for (size_t idx{0U}; idx < routeCount; ++idx)
    {
        const Route &route{routes[idx]};
        const bool match{route.prefix ? path.starts_with(route.path) : path == route.path};
        if (!match)
        {
            continue;
        }
        pathMatched = true;
        if (route.method != slot.method)
        {
            continue;
        }
        if (!route.prefix)
        {
            exactMatch = &route;
            break;
        }
        if (prefixMatch == nullptr || route.path.size() > prefixMatch->path.size())
        {
            prefixMatch = &route;
        }
    }
    const Route *const matched{exactMatch != nullptr ? exactMatch : prefixMatch};
    if (matched == nullptr)
    {
        if (pathMatched)
        {
            sendError(slot, Status::MethodNotAllowed);
        }
        else
        {
            Request request{slot, {}};
            onNotFound(request);
            finishDispatch(slot);
        }
        return;
    }
    if (slot.chunked)
    {
        sendError(slot, Status::LengthRequired);
        return;
    }
    if (matched->stream)
    {
        dispatchRoute(slot, *matched);
        return;
    }
    if (slot.contentLength != 0U)
    {
        if (slot.expectContinue)
        {
            Request request{slot, {}};
            request.sendContinue();
        }
        slot.body.clear();
        slot.body.reserve(slot.contentLength);
        slot.matchedRoute = matched;
        slot.state = State::Body;
        slot.deadline = make_timeout_time_us(bodyTimeoutUs);
        return;
    }
    dispatchRoute(slot, *matched);
}

void WebServerService::onHtml(Request &request)
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/index.html.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(request, content, "text/html", etag, true);
}

void WebServerService::onNotFound(Request &request)
{
    if (const auto ip{ConnectivityService::getHotspotIp()}; ip.has_value())
    {
        std::array<char, 38U> location{};
        const auto [end, _]{std::format_to_n(location.begin(),
                                             location.size(),
                                             "http://{}.{}.{}.{}/#/connectivity",
                                             (*ip)[0U],
                                             (*ip)[1U],
                                             (*ip)[2U],
                                             (*ip)[3U])};
        request.addHeader("Location", std::string_view{location.data(), static_cast<size_t>(end - location.begin())});
        request.send(Status::Found, "text/plain", "");
    }
    else
    {
        request.send(Status::NotFound);
    }
}

void WebServerService::onPatchRest(Request &request)
{
    if (istartsWith(request.contentType(), "application/json"))
    {
        const std::string_view body{request.body()};
        JsonDocument doc{};
        if (deserializeJson(doc, body.data(), body.size()) == DeserializationError::Code::Ok &&
            doc.is<JsonObjectConst>())
        {
            const std::string_view destination{request.arg()};
            if (!destination.empty())
            {
                DeviceService::receive(doc.as<JsonObjectConst>(), name, destination);
            }
            else
            {
                for (const JsonPairConst pair : doc.as<JsonObjectConst>())
                {
                    if (pair.value().is<JsonObjectConst>())
                    {
                        DeviceService::receive(pair.value().as<JsonObjectConst>(),
                                               name,
                                               std::string_view{pair.key().c_str(), pair.key().size()});
                    }
                }
            }
            request.send(Status::NoContent);
            return;
        }
    }
    request.send(Status::BadRequest);
}

err_t WebServerService::onRecv(void *arg, tcp_pcb *tpcb, pbuf *p, err_t err)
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

void WebServerService::onStream(Method method, std::string_view path, RouteHandler handler, bool prefix)
{
    registerRoute(method, path, handler, prefix, true);
}

bool WebServerService::parseHeader(Slot &slot, std::string_view line)
{
    const size_t colon{line.find(':')};
    if (colon == std::string_view::npos || colon == 0U)
    {
        return false;
    }
    const std::string_view key{line.substr(0U, colon)};
    const std::string_view value{trim(line.substr(colon + 1U))};
    if (iequals(key, "content-length"))
    {
        size_t parsed{0U};
        const auto [ptr, ec]{std::from_chars(value.data(), value.data() + value.size(), parsed)};
        if (ec != std::errc{} || ptr != value.data() + value.size())
        {
            return false;
        }
        if (slot.hasContentLength && slot.contentLength != parsed)
        {
            return false;
        }
        slot.hasContentLength = true;
        slot.contentLength = parsed;
    }
    else if (iequals(key, "content-type"))
    {
        const size_t len{std::min(value.size(), slot.contentTypeBuf.size())};
        std::copy_n(value.data(), len, slot.contentTypeBuf.data());
        slot.contentTypeLen = static_cast<uint8_t>(len);
    }
    else if (iequals(key, "if-none-match"))
    {
        const size_t len{std::min(value.size(), slot.ifNoneMatchBuf.size())};
        std::copy_n(value.data(), len, slot.ifNoneMatchBuf.data());
        slot.ifNoneMatchLen = static_cast<uint8_t>(len);
    }
    else if (iequals(key, "expect"))
    {
        if (iequals(value, "100-continue"))
        {
            slot.expectContinue = true;
        }
    }
    else if (iequals(key, "transfer-encoding"))
    {
        slot.chunked = true;
    }
    else if (iequals(key, "upgrade"))
    {
        if (iequals(value, "websocket"))
        {
            slot.webSocketUpgrade = true;
        }
    }
    else if (iequals(key, "sec-websocket-key"))
    {
        if (value.size() <= slot.webSocketKeyBuf.size())
        {
            std::copy_n(value.data(), value.size(), slot.webSocketKeyBuf.data());
            slot.webSocketKeyLen = static_cast<uint8_t>(value.size());
        }
    }
    return true;
}

WebServerService::Method WebServerService::parseMethod(std::string_view token)
{
    if (token == "GET")
    {
        return Method::Get;
    }
    if (token == "HEAD")
    {
        return Method::Head;
    }
    if (token == "PATCH")
    {
        return Method::Patch;
    }
    if (token == "POST")
    {
        return Method::Post;
    }
    if (token == "PUT")
    {
        return Method::Put;
    }
    return Method::Unknown;
}

bool WebServerService::parseRequestLine(Slot &slot, std::string_view line)
{
    const size_t sp1{line.find(' ')};
    if (sp1 == std::string_view::npos || sp1 == 0U)
    {
        sendError(slot, Status::BadRequest);
        return false;
    }
    const size_t sp2{line.find(' ', sp1 + 1U)};
    if (sp2 == std::string_view::npos || sp2 == sp1 + 1U)
    {
        sendError(slot, Status::BadRequest);
        return false;
    }
    const std::string_view methodToken{line.substr(0U, sp1)};
    const std::string_view target{line.substr(sp1 + 1U, sp2 - (sp1 + 1U))};
    const std::string_view version{line.substr(sp2 + 1U)};
    if (version != "HTTP/1.1" && version != "HTTP/1.0")
    {
        sendError(slot, Status::BadRequest);
        return false;
    }
    const size_t queryPos{target.find('?')};
    const std::string_view rawPath{queryPos == std::string_view::npos ? target : target.substr(0U, queryPos)};
    const Status decodeStatus{decodePath(rawPath, slot.pathBuf, slot.pathLen)};
    if (decodeStatus != Status::Ok)
    {
        sendError(slot, decodeStatus);
        return false;
    }
    slot.method = parseMethod(methodToken);
    return true;
}

void WebServerService::pollBody(Slot &slot)
{
    size_t budget{maxReadPerTick};
    std::array<uint8_t, 256U> chunk{};
    while (slot.state == State::Body && budget != 0U)
    {
        const size_t remaining{slot.contentLength - slot.body.size()};
        const size_t toRead{std::min({remaining, budget, chunk.size()})};
        const size_t count{readSlot(slot, std::span{chunk}.first(toRead))};
        if (count == 0U)
        {
            if (!isSlotConnected(slot) || time_reached(slot.deadline))
            {
                closeSlot(slot);
            }
            return;
        }
        slot.body.append(reinterpret_cast<const char *>(chunk.data()), count);
        slot.deadline = make_timeout_time_us(bodyTimeoutUs);
        budget -= count;
        if (slot.body.size() == slot.contentLength)
        {
            dispatchRoute(slot, *slot.matchedRoute);
            return;
        }
    }
}

void WebServerService::pollHead(Slot &slot)
{
    size_t budget{maxReadPerTick};
    while ((slot.state == State::RequestLine || slot.state == State::Headers) && budget != 0U)
    {
        bool gotNewline{false};
        bool dead{false};
        cyw43_arch_lwip_begin();
        uint16_t consumed{0U};
        while (slot.socket.rxHead != nullptr && budget != 0U)
        {
            pbuf *const head{slot.socket.rxHead};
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
                continue;
            }
            const auto *const data{static_cast<const uint8_t *>(head->payload)};
            const char ch{static_cast<char>(data[slot.socket.rxOffset])};
            ++slot.socket.rxOffset;
            ++consumed;
            --budget;
            ++slot.headerBytes;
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
            if (ch == '\r')
            {
                continue;
            }
            if (ch == '\n')
            {
                gotNewline = true;
                break;
            }
            if (slot.lineLen < slot.lineBuf.size())
            {
                slot.lineBuf[slot.lineLen] = ch;
                ++slot.lineLen;
            }
            else
            {
                slot.lineOverflow = true;
            }
        }
        if (consumed != 0U && slot.socket.pcb != nullptr)
        {
            tcp_recved(slot.socket.pcb, consumed);
        }
        dead = slot.socket.rxHead == nullptr && (slot.socket.pcb == nullptr || slot.socket.peerClosed);
        cyw43_arch_lwip_end();

        if (!gotNewline)
        {
            if (dead || time_reached(slot.deadline))
            {
                closeSlot(slot);
            }
            return;
        }
        if (slot.state == State::RequestLine)
        {
            if (slot.lineLen == 0U && !slot.lineOverflow)
            {
                continue;
            }
            if (slot.lineOverflow)
            {
                sendError(slot, Status::UriTooLong);
                return;
            }
            const std::string_view line{slot.lineBuf.data(), slot.lineLen};
            slot.lineLen = 0U;
            if (!parseRequestLine(slot, line))
            {
                return;
            }
            slot.state = State::Headers;
            slot.deadline = make_timeout_time_us(headerTimeoutUs);
            continue;
        }
        if (slot.lineLen == 0U && !slot.lineOverflow)
        {
            onHeadersComplete(slot);
            return;
        }
        if (!slot.lineOverflow)
        {
            const std::string_view line{slot.lineBuf.data(), slot.lineLen};
            if (!parseHeader(slot, line))
            {
                sendError(slot, Status::BadRequest);
                return;
            }
        }
        slot.lineLen = 0U;
        slot.lineOverflow = false;
    }
}

void WebServerService::pollSlot(Slot &slot)
{
    if (slot.state == State::Sending)
    {
        cyw43_arch_lwip_begin();
        const bool dead{slot.socket.pcb == nullptr};
        cyw43_arch_lwip_end();
        if (dead || time_reached(slot.deadline))
        {
            closeSlot(slot);
            return;
        }
        writePending(slot);
        if (isSendComplete(slot))
        {
            closeSlot(slot);
        }
        return;
    }
    if (slot.state == State::RequestLine || slot.state == State::Headers)
    {
        pollHead(slot);
    }
    if (slot.state == State::Body)
    {
        pollBody(slot);
    }
}

size_t WebServerService::readSlot(Slot &slot, std::span<uint8_t> dst)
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
        if (chunk != 0U)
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
    if (copied != 0U && slot.socket.pcb != nullptr)
    {
        tcp_recved(slot.socket.pcb, static_cast<uint16_t>(copied));
    }
    cyw43_arch_lwip_end();
    return copied;
}

void WebServerService::registerRoute(Method method, std::string_view path, RouteHandler handler, bool prefix,
                                     bool stream)
{
    if (handler == nullptr || routeCount >= routes.size())
    {
        return;
    }
    routes[routeCount] = Route{method, path, handler, prefix, stream};
    ++routeCount;
}

void WebServerService::sendError(Slot &slot, Status status)
{
    Request request{slot, {}};
    request.send(status);
    finishDispatch(slot);
}

void WebServerService::serveAsset(Request &request, std::span<const char> content, std::string_view mimeType,
                                  const std::array<char, 11U> &etag, bool corsHead)
{
    const std::string_view tag{etag.data(), etag.size() - 1U};
    if (request.ifNoneMatch() == tag)
    {
        request.addHeader("ETag", tag);
        request.send(Status::NotModified);
        return;
    }
    request.addHeader("Content-Encoding", "gzip");
    request.addHeader("ETag", tag);
    if (corsHead && request.method() == Method::Head)
    {
        request.addHeader("Access-Control-Allow-Methods", "HEAD,GET");
        request.addHeader("Access-Control-Allow-Origin", "*");
    }
    request.sendStatic(Status::Ok, mimeType, content);
}

std::string_view WebServerService::statusText(Status status)
{
    switch (status)
    {
    case Status::Ok:
        return "200 OK";
    case Status::NoContent:
        return "204 No Content";
    case Status::Found:
        return "302 Found";
    case Status::NotModified:
        return "304 Not Modified";
    case Status::BadRequest:
        return "400 Bad Request";
    case Status::NotFound:
        return "404 Not Found";
    case Status::MethodNotAllowed:
        return "405 Method Not Allowed";
    case Status::LengthRequired:
        return "411 Length Required";
    case Status::UriTooLong:
        return "414 URI Too Long";
    case Status::InternalServerError:
        return "500 Internal Server Error";
    case Status::ServiceUnavailable:
        return "503 Service Unavailable";
    case Status::InsufficientStorage:
        return "507 Insufficient Storage";
    }
    return "500 Internal Server Error";
}

char WebServerService::toLowerAscii(char ch)
{
    return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + ('a' - 'A')) : ch;
}

std::string_view WebServerService::trim(std::string_view sv)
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

void WebServerService::writeHead(Slot &slot, Status status, std::string_view contentType, size_t bodySize,
                                 bool includeLength)
{
    slot.txBuffer.clear();
    slot.txOffset = 0U;
    slot.txFlash = {};
    slot.txFlashOffset = 0U;
    slot.txBuffer.append("HTTP/1.1 ");
    slot.txBuffer.append(statusText(status));
    slot.txBuffer.append("\r\n");
    if (!slot.extraHeaders.empty())
    {
        slot.txBuffer.append(slot.extraHeaders);
    }
    if (!contentType.empty())
    {
        slot.txBuffer.append("Content-Type: ");
        slot.txBuffer.append(contentType);
        slot.txBuffer.append("\r\n");
    }
    if (includeLength)
    {
        std::array<char, 16U> lenBuf{};
        const auto [ptr, ec]{std::to_chars(lenBuf.data(), lenBuf.data() + lenBuf.size(), bodySize)};
        if (ec == std::errc{})
        {
            slot.txBuffer.append("Content-Length: ");
            slot.txBuffer.append(lenBuf.data(), static_cast<size_t>(ptr - lenBuf.data()));
            slot.txBuffer.append("\r\n");
        }
    }
    slot.txBuffer.append("Connection: close\r\n\r\n");
}

void WebServerService::writePending(Slot &slot)
{
    bool queued{false};
    bool fatal{false};
    cyw43_arch_lwip_begin();
    if (slot.socket.pcb == nullptr)
    {
        fatal = true;
    }
    else
    {
        while (slot.txOffset < slot.txBuffer.size())
        {
            const uint16_t sndbuf{tcp_sndbuf(slot.socket.pcb)};
            if (sndbuf == 0U)
            {
                break;
            }
            const uint16_t chunk{static_cast<uint16_t>(
                std::min<size_t>({slot.txBuffer.size() - slot.txOffset, sndbuf, static_cast<size_t>(TCP_MSS)}))};
            const err_t err{
                tcp_write(slot.socket.pcb, slot.txBuffer.data() + slot.txOffset, chunk, TCP_WRITE_FLAG_COPY)};
            if (err == err_enum_t::ERR_OK)
            {
                slot.txOffset += chunk;
                queued = true;
            }
            else if (err == err_enum_t::ERR_MEM)
            {
                break;
            }
            else
            {
                fatal = true;
                break;
            }
        }
        if (!fatal && slot.txOffset >= slot.txBuffer.size())
        {
            while (slot.txFlashOffset < slot.txFlash.size())
            {
                const uint16_t sndbuf{tcp_sndbuf(slot.socket.pcb)};
                if (sndbuf == 0U)
                {
                    break;
                }
                const uint16_t chunk{static_cast<uint16_t>(std::min<size_t>(
                    {slot.txFlash.size() - slot.txFlashOffset, sndbuf, static_cast<size_t>(TCP_MSS)}))};
                const err_t err{tcp_write(slot.socket.pcb, slot.txFlash.data() + slot.txFlashOffset, chunk, 0U)};
                if (err == err_enum_t::ERR_OK)
                {
                    slot.txFlashOffset += chunk;
                    queued = true;
                }
                else if (err == err_enum_t::ERR_MEM)
                {
                    break;
                }
                else
                {
                    fatal = true;
                    break;
                }
            }
        }
        if (queued && !fatal)
        {
            static_cast<void>(tcp_output(slot.socket.pcb));
        }
    }
    cyw43_arch_lwip_end();

    if (fatal)
    {
        slot.txOffset = slot.txBuffer.size();
        slot.txFlashOffset = slot.txFlash.size();
    }
    else if (queued)
    {
        slot.deadline = make_timeout_time_us(sendTimeoutUs);
    }
}

void WebServerService::Request::addHeader(std::string_view key, std::string_view value)
{
    if (slot.responded || slot.taken)
    {
        return;
    }
    slot.extraHeaders.append(key);
    slot.extraHeaders.append(": ");
    slot.extraHeaders.append(value);
    slot.extraHeaders.append("\r\n");
}

std::string_view WebServerService::Request::arg() const { return routeArg; }

std::string_view WebServerService::Request::body() const { return slot.body; }

void WebServerService::Request::close() { closeSlot(slot); }

bool WebServerService::Request::connected() const { return isSlotConnected(slot); }

size_t WebServerService::Request::contentLength() const { return slot.contentLength; }

std::string_view WebServerService::Request::contentType() const
{
    return {slot.contentTypeBuf.data(), slot.contentTypeLen};
}

bool WebServerService::Request::expectContinue() const { return slot.expectContinue; }

bool WebServerService::Request::hasContentLength() const { return slot.hasContentLength; }

std::string_view WebServerService::Request::ifNoneMatch() const
{
    return {slot.ifNoneMatchBuf.data(), slot.ifNoneMatchLen};
}

bool WebServerService::Request::isWebSocketUpgrade() const { return slot.webSocketUpgrade; }

WebServerService::Method WebServerService::Request::method() const { return slot.method; }

std::string_view WebServerService::Request::path() const { return {slot.pathBuf.data(), slot.pathLen}; }

size_t WebServerService::Request::read(std::span<uint8_t> dst) { return readSlot(slot, dst); }

void WebServerService::Request::send(Status status) { send(status, {}, {}); }

void WebServerService::Request::send(Status status, std::string_view contentType, std::string_view body)
{
    if (slot.responded || slot.taken)
    {
        return;
    }
    const bool noBody{status == Status::NoContent || status == Status::NotModified};
    const bool omitPayload{noBody || slot.method == Method::Head};
    writeHead(slot, status, contentType, noBody ? 0U : body.size(), !noBody);
    if (!omitPayload && !body.empty())
    {
        slot.txBuffer.append(body);
    }
    slot.responded = true;
    slot.state = State::Sending;
    slot.deadline = make_timeout_time_us(sendTimeoutUs);
    writePending(slot);
}

void WebServerService::Request::sendContinue()
{
    if (slot.responded || slot.taken)
    {
        return;
    }
    static constexpr std::string_view cont{"HTTP/1.1 100 Continue\r\n\r\n"};
    cyw43_arch_lwip_begin();
    if (slot.socket.pcb != nullptr && !slot.socket.peerClosed &&
        tcp_write(slot.socket.pcb, cont.data(), static_cast<uint16_t>(cont.size()), 0U) == err_enum_t::ERR_OK)
    {
        static_cast<void>(tcp_output(slot.socket.pcb));
    }
    cyw43_arch_lwip_end();
}

void WebServerService::Request::sendStatic(Status status, std::string_view contentType, std::span<const char> body)
{
    if (slot.responded || slot.taken)
    {
        return;
    }
    const bool noBody{status == Status::NoContent || status == Status::NotModified};
    const bool omitPayload{noBody || slot.method == Method::Head};
    writeHead(slot, status, contentType, noBody ? 0U : body.size(), !noBody);
    if (!omitPayload && !body.empty())
    {
        slot.txFlash = body;
    }
    slot.responded = true;
    slot.state = State::Sending;
    slot.deadline = make_timeout_time_us(sendTimeoutUs);
    writePending(slot);
}

bool WebServerService::Request::takeSocket(RawSocket &dst, void *arg, tcp_recv_fn recvFn, tcp_err_fn errFn)
{
    cyw43_arch_lwip_begin();
    dst.pcb = slot.socket.pcb;
    dst.rxHead = slot.socket.rxHead;
    dst.rxOffset = slot.socket.rxOffset;
    dst.peerClosed = slot.socket.peerClosed;
    slot.socket.pcb = nullptr;
    slot.socket.rxHead = nullptr;
    slot.socket.rxOffset = 0U;
    slot.socket.peerClosed = false;
    slot.taken = true;
    if (dst.pcb != nullptr)
    {
        tcp_nagle_disable(dst.pcb);
        tcp_arg(dst.pcb, arg);
        tcp_recv(dst.pcb, recvFn);
        tcp_err(dst.pcb, errFn);
    }
    const bool ok{dst.pcb != nullptr && !dst.peerClosed};
    cyw43_arch_lwip_end();
    return ok;
}

std::string_view WebServerService::Request::webSocketKey() const
{
    return {slot.webSocketKeyBuf.data(), slot.webSocketKeyLen};
}

void WebServerService::Slot::reset()
{
    method = Method::Unknown;
    lineLen = 0U;
    pathLen = 0U;
    contentTypeLen = 0U;
    ifNoneMatchLen = 0U;
    webSocketKeyLen = 0U;
    headerBytes = 0U;
    contentLength = 0U;
    txOffset = 0U;
    txFlashOffset = 0U;
    lineOverflow = false;
    hasContentLength = false;
    expectContinue = false;
    chunked = false;
    webSocketUpgrade = false;
    responded = false;
    taken = false;
    deadline = nil_time;
    matchedRoute = nullptr;
    txFlash = {};
    body.clear();
    if (body.capacity() > 256U)
    {
        body.shrink_to_fit();
    }
    extraHeaders.clear();
    if (extraHeaders.capacity() > 256U)
    {
        extraHeaders.shrink_to_fit();
    }
    txBuffer.clear();
    if (txBuffer.capacity() > 512U)
    {
        txBuffer.shrink_to_fit();
    }
}
