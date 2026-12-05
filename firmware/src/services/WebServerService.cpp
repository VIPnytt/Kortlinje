// WebServerService.cpp
#include "services/WebServerService.h"

#include "handlers/EmbedHandler.h"
#include "services/DeviceService.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <uri/UriBraces.h>

void WebServerService::begin()
{
    http.collectHeaders("Content-Type", "If-None-Match");
    http.onNotFound(&onNotFound);
    http.on("/", http_method::HTTP_GET, &onHtml);
    http.on("/", http_method::HTTP_HEAD, &onHtml);
    http.on("/favicon.svg", http_method::HTTP_GET, &onGetSvg);
    http.on("/index.css", http_method::HTTP_GET, &onGetCss);
    http.on("/index.js", http_method::HTTP_GET, &onGetJavascript);
    http.on(UriBraces("/rest/{}"), http_method::HTTP_GET, &onGetRest);
    http.on(UriBraces("/rest/{}"), http_method::HTTP_PATCH, &onPatchRest);
    http.begin();
    socket.begin();
}

void WebServerService::handle()
{
    http.handleClient();
    socket.handle();
}

void WebServerService::onGetCss()
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/index.css.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(content, "text/css", etag);
}

void WebServerService::onGetJavascript()
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/index.js.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(content, "text/javascript", etag);
}

void WebServerService::onGetSvg()
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/favicon.svg.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(content, "image/svg+xml", etag);
}

void WebServerService::onHtml()
{
    static constexpr auto content{EmbedHandler::embed<char>({
#embed "../../../webui/dist/index.html.gz"
    })};
    static constexpr std::array<char, 11U> etag{WebServerService::etag(content)};
    serveAsset(content, "text/html", etag, true);
}

void WebServerService::onGetRest()
{
    const String &arg{http.pathArg(0)};
    const std::string_view module{arg.c_str(), arg.length()};
    const JsonObjectConst transmits{DeviceService::getTransmits()};
    const JsonVariantConst target{module.empty() ? JsonVariantConst{transmits} : transmits[module]};
    if (!target.isNull())
    {
        std::string body{};
        body.reserve(measureJson(target));
        serializeJson(target, body);
        http.send_P(t_http_codes::HTTP_CODE_OK, "application/json", body.data(), body.size());
    }
    else
    {
        http.send(t_http_codes::HTTP_CODE_NO_CONTENT);
    }
}

void WebServerService::onNotFound()
{
    if (WiFi.getMode() == WiFiMode_t::WIFI_AP)
    {
        std::array<char, 38U> location{};
        const IPAddress addr{WiFi.softAPIP()};
        std::snprintf(location.data(),
                      location.size(),
                      "http://%u.%u.%u.%u/#/connectivity",
                      addr[0U],
                      addr[1U],
                      addr[2U],
                      addr[3U]);
        http.sendHeader("Location", location.data(), true);
        http.send(t_http_codes::HTTP_CODE_FOUND, "text/plain", "");
    }
    else
    {
        http.send(t_http_codes::HTTP_CODE_NOT_FOUND);
    }
}

void WebServerService::onPatchRest()
{
    if (http.hasHeader("Content-Type"))
    {
        const String &contentType{http.header("Content-Type")};
        if (std::string_view{contentType.c_str(), contentType.length()}.starts_with("application/json"))
        {
            const String &body{http.arg("plain")};
            JsonDocument doc{};
            if (deserializeJson(doc, body.c_str(), body.length()) == DeserializationError::Code::Ok &&
                doc.is<JsonObjectConst>())
            {
                const String &arg{http.pathArg(0)};
                const std::string_view destination{arg.c_str(), arg.length()};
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
                http.send(t_http_codes::HTTP_CODE_NO_CONTENT);
                return;
            }
        }
    }
    http.send(t_http_codes::HTTP_CODE_BAD_REQUEST);
}

void WebServerService::serveAsset(std::span<const char> content, const char *mimeType,
                                  const std::array<char, 11U> &etag, bool corsHead)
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
