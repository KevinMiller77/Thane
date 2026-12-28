#pragma once

#include <optional>
#include <stop_token>

#include <Core/ThaneCommon.h>
#include <Platform/HID/SwitchReport.h>

namespace Thane {
    std::optional<StickRanges> StartSwitch2ProOnCable(uint64 inputDeviceId, const std::stop_token& stop);
}
