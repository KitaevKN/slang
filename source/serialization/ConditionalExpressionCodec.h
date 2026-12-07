// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ConditionalExpressionRecords.h"
#include "ConditionalExpressionSnapshot.h"
#include "ExpressionCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<ConditionalExpressionPayload, std::string>
captureConditionalExpression(
    const ast::Compilation& compilation, const ast::ConditionalExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Pattern&)> patternReference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxConditions = 1'000'000);
SLANG_EXPORT nonstd::expected<ast::ConditionalExpression*, std::string>
restoreConditionalExpression(ast::Compilation& compilation,
                             const ConditionalExpressionPayload& value,
                             const SymbolRestoreContext& context,
                             function_ref<ast::Expression*(const Reference&)> resolveExpression,
                             function_ref<const ast::Pattern*(const Reference&)> resolvePattern,
                             function_ref<const ConstantValue*(ValueId)> resolveValue,
                             std::span<const BuiltinReference> builtins = {},
                             uint64_t maxAttributes = 1'000'000,
                             uint64_t maxConditions = 1'000'000);

} // namespace slang::serialization::detail
