// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "VariableRecords.h"

namespace slang::serialization::detail {

struct FieldPayload : VariablePayload {
    uint64_t bitOffset = 0;
    uint32_t fieldIndex = 0;
    uint32_t randMode = 0;
};

SLANG_EXPORT bool validateFieldPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateFieldState(const FieldPayload& value,
                                     std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeFieldPayload(
    const FieldPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<FieldPayload, std::string> decodeFieldPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
