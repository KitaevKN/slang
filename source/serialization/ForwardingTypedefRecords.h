// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct ForwardingTypedefPayload {
    SymbolPayload common;
    Reference next;
    uint32_t restriction = 0;
    // Zero denotes an absent visibility modifier; all Visibility codes are nonzero.
    uint32_t visibility = 0;
};

SLANG_EXPORT bool validateForwardingTypedefPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateForwardingTypedefState(const ForwardingTypedefPayload& value);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeForwardingTypedefPayload(
    const ForwardingTypedefPayload& value);
SLANG_EXPORT nonstd::expected<ForwardingTypedefPayload, std::string> decodeForwardingTypedefPayload(
    std::span<const byte> bytes, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
