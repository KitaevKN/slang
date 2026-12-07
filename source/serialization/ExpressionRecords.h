// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

// Common prefix of concrete expression records, not a standalone AST factory.
struct ExpressionPayload {
    uint32_t kind = 0;
    Reference type;
    SyntaxId syntax;
    LocationId start;
    LocationId end;
    ValueId constant;
    std::vector<Reference> attributes;
    bool operator==(const ExpressionPayload&) const = default;
};

SLANG_EXPORT bool validateExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateExpressionState(const ExpressionPayload& value,
                                          std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeExpressionPayload(
    const ExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ExpressionPayload, std::string> decodeExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
