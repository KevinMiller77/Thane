#pragma once

#include <atomic>
#include <optional>
#include <string>

#include <Platform/HID/SwitchReport.h>

namespace Thane {
    std::optional<StickRanges> StartSwitchProOverHid(const std::wstring& path, bool isBluetooth, const std::atomic<bool>& isCancelled);
}
