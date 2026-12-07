// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionRecords.h"

#include "slang/ast/Expression.h"

namespace slang::serialization::detail {

struct ConcatenationPayload {
    ExpressionPayload common;
    std::vector<Reference> operands;
    Reference count;
};

SLANG_EXPORT bool validateConcatenationState(const ConcatenationPayload& value,
                                             std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT bool validateConcatenationPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateReplicationPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeConcatenationPayload(
    const ConcatenationPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ConcatenationPayload, std::string> decodeConcatenationPayload(
    std::span<const byte> bytes, ast::ExpressionKind kind,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxOperands = 1'000'000,
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
