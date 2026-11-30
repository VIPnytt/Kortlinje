#include "extensions/WebUiExtension.h"

#include "extensions/WebSocketExtension.h"
#include "handlers/EmbedHandler.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"

#include <HTTPClient.h>
#include <array>
#include <cstring>

void WebUiExtension::begin()
{
    WebServerService::http.on("/", http_method::HTTP_GET, &onHtml);
    WebServerService::http.on("/", http_method::HTTP_HEAD, &onHtml);
    WebServerService::http.on("/favicon.svg", http_method::HTTP_GET, &onGetSvg);
    WebServerService::http.on("/index.css", http_method::HTTP_GET, &onGetCss);
    WebServerService::http.on("/index.js", http_method::HTTP_GET, &onGetJavascript);
}

void WebUiExtension::handle()
{
    if (render && pending && WebSocketExtension::server().count() != 0U)
    {
        pending = false;
        const auto frame{DisplayService::getFrame()};
        render = false;
        if (!WebSocketExtension::server().binaryAll(frame))
        {
            ++interval;
            render = true;
        }
        add_alarm_in_us(interval, &onAlarm, this, true);
    }
}

int64_t WebUiExtension::onAlarm(alarm_id_t id, void *user_data)
{
    static_cast<void>(id);
    auto *self{static_cast<WebUiExtension *>(user_data)};
    self->pending = true;
    return 0LL;
}

void WebUiExtension::onGetCss()
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/index.css.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(content, "text/css", etag);
}

void WebUiExtension::onGetJavascript()
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/index.js.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(content, "text/javascript", etag);
}

void WebUiExtension::onGetSvg()
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/favicon.svg.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(content, "image/svg+xml", etag);
}

void WebUiExtension::onHtml()
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/index.html.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(content, "text/html", etag, true);
}

void WebUiExtension::serveAsset(std::span<const char> content, const char *mimeType, const std::array<char, 11U> &etag,
                                bool corsHead)
{
    WebServer &http{WebServerService::http};
    if (http.hasHeader("If-None-Match") && std::strcmp(http.header("If-None-Match").c_str(), etag.data()) == 0)
    {
        http.sendHeader("ETag", etag.data(), false);
        http.setContentLength(content.size());
        http.send(t_http_codes::HTTP_CODE_NOT_MODIFIED);
        return;
    }
    http.sendHeader("Content-Encoding", "gzip", false);
    http.sendHeader("ETag", etag.data(), false);
    if (corsHead && http.method() == http_method::HTTP_HEAD)
    {
        http.sendHeader("Access-Control-Allow-Methods", "HEAD,GET", false);
        http.sendHeader("Access-Control-Allow-Origin", "*", false);
    }
    http.send_P(t_http_codes::HTTP_CODE_OK, mimeType, content.data(), content.size());
}
