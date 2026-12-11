#include "handlers/CertificateHandler.h"

#include "handlers/EmbedHandler.h"

/** @brief Return the shared embedded CA bundle PEM bytes. */
std::span<const uint8_t> CertificateHandler::pem()
{
    static constexpr auto data{EmbedHandler::embed<uint8_t>({
#embed "../../../x509/cacert.pem"
    })};
    return data;
}
