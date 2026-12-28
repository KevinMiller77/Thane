#pragma once

#include <atomic>
#include <optional>
#include <string>

#include <Platform/HID/SwitchReport.h>

namespace Thane {
    std::optional<StickRanges> StartSwitch2ProOnCable(const std::wstring& inputPath, const std::atomic<bool>& isCancelled);
}
