// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ConversionExpressionRecords.h"
#include "ConversionExpressionSnapshot.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<ConversionExpressionPayload, std::string> captureConversionExpression(
    const ast::Compilation& compilation, const ast::ConversionExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<ast::ConversionExpression*, std::string> restoreConversionExpression(
    ast::Compilation& compilation, const ConversionExpressionPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
