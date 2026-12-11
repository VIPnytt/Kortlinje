#pragma once

#include "modules/HandlerModule.h"

#include <cstdint>
#include <span>

class CertificateHandler final : public HandlerModule
{
public:
    [[nodiscard]] static std::span<const uint8_t> pem();
};
