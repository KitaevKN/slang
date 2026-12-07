// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ConcatenationRecords.h"
#include "ConcatenationSnapshot.h"
#include "ExpressionCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<ConcatenationPayload, std::string> captureConcatenation(
    const ast::Compilation& compilation, const ast::Expression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)>
        expressionReference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxOperands = 1'000'000,
    uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<ast::Expression*, std::string> restoreConcatenation(
    ast::Compilation& compilation, const ConcatenationPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxOperands = 1'000'000,
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
