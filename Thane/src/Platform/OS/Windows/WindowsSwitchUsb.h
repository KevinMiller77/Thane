#pragma once

#include <optional>
#include <stop_token>
#include <string>

#include <Platform/HID/SwitchReport.h>

namespace Thane {
    std::optional<StickRanges> StartSwitch2ProOnCable(const std::wstring& inputPath, const std::stop_token& stop);
}
