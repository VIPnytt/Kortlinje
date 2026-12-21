#include "handlers/HttpHandler.h"

#include "constants/Kortlinje.h"
#include "handlers/CertificateHandler.h"

#include <BearSSLHelpers.h>
#include <HTTPClient.h>
#include <Stream.h>
#include <WiFiClientSecure.h>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <string>
#include <vector>

namespace
{
constexpr const char *userAgent{std::define_static_string(std::string{"Kortlinje/"} + Kortlinje::version +
                                                          " (RP2350; +https://github.com/VIPnytt/Kortlinje)")};

class VectorStream final : public Stream
{
public:
    explicit VectorStream(std::vector<char> &out) : body(out) {}

    size_t write(uint8_t byte) override
    {
        body.push_back(static_cast<char>(byte));
        return 1U;
    }

    size_t write(const uint8_t *buffer, size_t size) override
    {
        if (buffer == nullptr || size == 0U)
        {
            return 0U;
        }
        const auto *chars{reinterpret_cast<const char *>(buffer)};
        body.insert(body.end(), chars, chars + size);
        return size;
    }

    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}

private:
    std::vector<char> &body;
};

const BearSSL::X509List &trustAnchors()
{
    const auto ca{CertificateHandler::pem()};
    static const BearSSL::X509List bundle{ca.data(), ca.size()};
    return bundle;
}
} // namespace

int HttpHandler::get(const char *url, std::vector<char> &body, const char *accept)
{
    BearSSL::WiFiClientSecure secure{};
    secure.setTrustAnchors(&trustAnchors());
    HTTPClient http{};
    http.setUserAgent(userAgent);
    if (!http.begin(secure, url))
    {
        return -1;
    }
    if (accept != nullptr)
    {
        http.addHeader("Accept", accept);
    }
    http.addHeader("Accept-Encoding", "identity");
    const int status{http.GET()};
    if (status == 200)
    {
        const int length{http.getSize()};
        if (length > 0)
        {
            body.reserve(static_cast<size_t>(length));
        }
        VectorStream writer(body);
        http.writeToStream(&writer);
    }
    http.end();
    return status;
}

int HttpHandler::head(const char *url, std::string &location)
{
    BearSSL::WiFiClientSecure secure{};
    secure.setTrustAnchors(&trustAnchors());
    HTTPClient http{};
    http.setFollowRedirects(followRedirects_t::HTTPC_DISABLE_FOLLOW_REDIRECTS);
    if (!http.begin(secure, url))
    {
        return -1;
    }
    http.setUserAgent(userAgent);
    const int status{http.sendRequest("HEAD")};
    const auto &_location{http.getLocation()};
    if (_location.length() != 0U)
    {
        location.assign(_location.c_str(), _location.length());
    }
    else
    {
        location.clear();
    }
    http.end();
    return status;
}
