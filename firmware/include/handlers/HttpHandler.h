#pragma once

#include "modules/HandlerModule.h"

#include <string>
#include <vector>

class HttpHandler final : public HandlerModule
{
public:
    [[nodiscard]] static int get(const char *url, std::vector<char> &body, const char *accept = nullptr);
    [[nodiscard]] static int head(const char *url, std::string &location);
};
