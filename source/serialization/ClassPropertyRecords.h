// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once
#include "VariableRecords.h"
namespace slang::serialization::detail {
struct ClassPropertyPayload : VariablePayload {
    uint32_t visibility = 0;
    uint32_t randMode = 0;
};
SLANG_EXPORT bool validateClassPropertyPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateClassPropertyState(const ClassPropertyPayload& value,
                                             std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeClassPropertyPayload(
    const ClassPropertyPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ClassPropertyPayload, std::string> decodeClassPropertyPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);
} // namespace slang::serialization::detail
