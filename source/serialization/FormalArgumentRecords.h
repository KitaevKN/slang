// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "VariableRecords.h"

namespace slang::serialization::detail {

struct FormalArgumentPayload : VariablePayload {
    uint32_t direction = 0;
    Reference mergedVariable;
    SyntaxId defaultSyntax;
    Reference defaultValue;
};

SLANG_EXPORT bool validateFormalArgumentPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateFormalArgumentState(const FormalArgumentPayload& value,
                                              std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeFormalArgumentPayload(
    const FormalArgumentPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<FormalArgumentPayload, std::string> decodeFormalArgumentPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
