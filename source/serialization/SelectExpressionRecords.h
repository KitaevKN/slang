// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionRecords.h"

#include "slang/ast/Expression.h"

namespace slang::serialization::detail {

struct SelectExpressionPayload {
    ExpressionPayload common;
    Reference value;
    Reference left;
    Reference right;
    uint32_t selectionKind = 0;
    bool warned = false;
};

SLANG_EXPORT bool validateSelectExpressionState(const SelectExpressionPayload& value,
                                                std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT bool validateElementSelectPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateRangeSelectPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeSelectExpressionPayload(
    const SelectExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<SelectExpressionPayload, std::string> decodeSelectExpressionPayload(
    std::span<const byte> bytes, ast::ExpressionKind kind,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
