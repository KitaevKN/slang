// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionCodec.h"

namespace slang::ast {
class UnaryExpression;
}

namespace slang::serialization::detail {

struct UnaryExpressionPayload {
    ExpressionPayload common;
    uint32_t op = 0;
    Reference operand;
    LocationId opStart;
    LocationId opEnd;
};

SLANG_EXPORT bool validateUnaryExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeUnaryExpressionPayload(
    const UnaryExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<UnaryExpressionPayload, std::string> decodeUnaryExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<UnaryExpressionPayload, std::string> captureUnaryExpression(
    const ast::Compilation& compilation, const ast::UnaryExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<ast::UnaryExpression*, std::string> restoreUnaryExpression(
    ast::Compilation& compilation, const UnaryExpressionPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
