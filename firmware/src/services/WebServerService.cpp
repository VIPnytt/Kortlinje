// WebServerService.cpp
#include "services/WebServerService.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <array>
#include <cstdio>

void WebServerService::begin()
{
    http.collectHeaders("Content-Type", "If-None-Match");
    http.onNotFound(&onNotFound);
    http.begin();
}

void WebServerService::handle() { http.handleClient(); }

void WebServerService::onNotFound()
{
    if (WiFi.getMode() == WIFI_AP)
    {
        std::array<char, 48U> location{};
        const IPAddress ip{WiFi.softAPIP()};
        std::snprintf(
            location.data(), location.size(), "http://%u.%u.%u.%u/#/connectivity", ip[0], ip[1], ip[2], ip[3]);
        http.sendHeader("Location", location.data(), true);
        http.send(t_http_codes::HTTP_CODE_FOUND, "text/plain", "");
    }
    else
    {
        http.send(t_http_codes::HTTP_CODE_NOT_FOUND);
    }
}
