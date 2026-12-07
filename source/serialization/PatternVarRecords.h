// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "VariableRecords.h"

namespace slang::serialization::detail {

struct PatternVarPayload : VariablePayload {
    Reference nextTemp;
};

SLANG_EXPORT bool validatePatternVarPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validatePatternVarState(const PatternVarPayload& value,
                                          std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodePatternVarPayload(
    const PatternVarPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<PatternVarPayload, std::string> decodePatternVarPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
