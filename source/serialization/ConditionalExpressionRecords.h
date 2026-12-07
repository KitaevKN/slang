// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionRecords.h"

namespace slang::serialization::detail {

struct ConditionalExpressionPayload {
    struct Condition {
        Reference expression;
        Reference pattern;
        bool operator==(const Condition&) const = default;
    };
    ExpressionPayload common;
    Reference left;
    Reference right;
    LocationId opLocation;
    bool isConst = false;
    bool isTrue = false;
    std::vector<Condition> conditions;
};

SLANG_EXPORT bool validateConditionalExpressionState(
    const ConditionalExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT bool validateConditionalExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeConditionalExpressionPayload(
    const ConditionalExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ConditionalExpressionPayload, std::string>
decodeConditionalExpressionPayload(std::span<const byte> bytes,
                                   std::span<const BuiltinReference> builtins = {},
                                   uint64_t maxAttributes = 1'000'000,
                                   uint64_t maxConditions = 1'000'000);

} // namespace slang::serialization::detail
