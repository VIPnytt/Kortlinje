#include "extensions/RestExtension.h"

#include "services/DeviceService.h"
#include "services/WebServerService.h"

#include <HTTPClient.h>
#include <string>
#include <string_view>
#include <uri/UriBraces.h>

/**
 * @brief Registers the RESTful GET and PATCH endpoint handlers.
 */
void RestExtension::begin()
{
    WebServerService::http.on(UriBraces("/rest/{}"), http_method::HTTP_GET, &onGet);
    WebServerService::http.on(UriBraces("/rest/{}"), http_method::HTTP_PATCH, &onPatch);
}

void RestExtension::onGet()
{
    WebServer &http{WebServerService::http};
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

void RestExtension::onPatch()
{
    WebServer &http{WebServerService::http};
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
