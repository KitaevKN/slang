// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct DeferredMemberPayload {
    SymbolPayload common;
    SyntaxId node;
};

SLANG_EXPORT bool validateDeferredMemberPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeDeferredMemberPayload(
    const DeferredMemberPayload& value);
SLANG_EXPORT nonstd::expected<DeferredMemberPayload, std::string> decodeDeferredMemberPayload(
    std::span<const byte> bytes, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
