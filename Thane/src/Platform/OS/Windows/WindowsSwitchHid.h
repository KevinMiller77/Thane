#pragma once

#include <optional>
#include <stop_token>
#include <string>

#include <Platform/HID/SwitchReport.h>

namespace Thane {
    std::optional<StickRanges> StartSwitchProOverHid(const std::wstring& path, bool isBluetooth, const std::stop_token& stop);
}
