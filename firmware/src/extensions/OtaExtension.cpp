#include "extensions/OtaExtension.h"

#include "constants/board.h"
#include "extensions/MqttExtension.h"
#include "fonts/KortlinjeFont.h"
#include "handlers/TextHandler.h"
#include "services/DeviceService.h"
#include "services/DisplayService.h"
#include "services/ModesService.h"

#include <Updater.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <hardware/watchdog.h>
#include <pico/platform.h>
#include <pico/time.h>
#include <span>

void OtaExtension::begin()
{
    WebServerService::onStream(WebServerService::Method::Post, "/ota", &onPost);
    transmit();
}

void OtaExtension::onPost(WebServerService::Request &request)
{
    const size_t contentLength{request.contentLength()};
    if (!request.hasContentLength() || contentLength == 0U)
    {
        request.send(WebServerService::Status::LengthRequired);
        return;
    }
    if (!Update.begin(contentLength, U_FLASH))
    {
        request.send(WebServerService::Status::InsufficientStorage);
        return;
    }
    onStart();
    if (request.expectContinue())
    {
        request.sendContinue();
    }
    static constexpr uint64_t dataTimeout{0b1ULL << 23U};
    std::array<uint8_t, 0b1U << 10U> buffer{};
    size_t remaining{contentLength};
    absolute_time_t deadline{make_timeout_time_us(dataTimeout)};
    bool ok{true};
    while (remaining != 0U)
    {
        watchdog_update();
        const size_t toRead{std::min(remaining, buffer.size())};
        const size_t count{request.read(std::span{buffer}.first(toRead))};
        if (count != 0U)
        {
            deadline = make_timeout_time_us(dataTimeout);
            if (Update.write(buffer.data(), count) != count)
            {
                ok = false;
                break;
            }
            remaining -= count;
            continue;
        }
        if (!request.connected() || time_reached(deadline))
        {
            ok = false;
            break;
        }
        sleep_us(0b1ULL << 10U);
    }
    if (ok && Update.end())
    {
        request.send(WebServerService::Status::Ok);
    }
    else
    {
        if (remaining != 0U)
        {
            Update.end(false);
        }
        request.send(WebServerService::Status::InternalServerError);
    }
    request.close();
    watchdog_update();
    sleep_us(0b1ULL << 17U);
    watchdog_reboot(0U, 0U, 0U);
    for (;;)
    {
        tight_loop_contents();
    }
}

void OtaExtension::onStart()
{
    ModesService::setActive(false);
    DisplayService::fillFrame(false);
    const KortlinjeFont font{};
    TextHandler("OTA", font).draw();
    DisplayService::setPower(true);
    MqttExtension::disconnect();
}

void OtaExtension::transmit()
{
    if constexpr (Kortlinje::board::type == "RP2350")
    {
        JsonDocument doc{};
        doc[Kortlinje::board::type].set(0xA0U | rp2350_rom_version());
        DeviceService::transmit(doc.as<JsonObjectConst>(), name);
    }
}
