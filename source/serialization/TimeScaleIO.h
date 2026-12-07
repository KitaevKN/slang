// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "BinaryIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

inline bool validTimeScale(const std::optional<TimeScale>& timeScale) {
    if (!timeScale)
        return true;
    for (auto value : {timeScale->base, timeScale->precision}) {
        if (!WireEnum<TimeUnit>::encode(value.unit) ||
            (value.magnitude != TimeScaleMagnitude::One &&
             value.magnitude != TimeScaleMagnitude::Ten &&
             value.magnitude != TimeScaleMagnitude::Hundred))
            return false;
    }
    return true;
}

inline bool readTimeValue(BinaryReader& reader, TimeScaleValue& value, bool present) {
    uint64_t unit, magnitude;
    if (!reader.read(unit, 4) || !reader.read(magnitude, 4))
        return false;
    if (!present)
        return !unit && !magnitude;
    auto decoded = WireEnum<TimeUnit>::decode(uint32_t(unit));
    if (!decoded || (magnitude != 1 && magnitude != 10 && magnitude != 100))
        return false;
    value = {*decoded, TimeScaleMagnitude(magnitude)};
    return true;
}

inline bool writeTimeScale(std::vector<byte>& bytes, const std::optional<TimeScale>& value) {
    if (!validTimeScale(value))
        return false;
    if (value) {
        for (auto scale : {value->base, value->precision}) {
            appendInteger(bytes, *WireEnum<TimeUnit>::encode(scale.unit), 4);
            appendInteger(bytes, uint8_t(scale.magnitude), 4);
        }
    }
    else {
        appendInteger(bytes, 0, 8);
        appendInteger(bytes, 0, 8);
    }
    return true;
}

} // namespace slang::serialization::detail
