// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionCodec.h"

namespace slang::ast {
class BinaryExpression;
}

namespace slang::serialization::detail {

struct BinaryExpressionPayload {
    ExpressionPayload common;
    uint32_t op = 0;
    Reference left;
    Reference right;
    LocationId opStart;
    LocationId opEnd;
};

SLANG_EXPORT bool validateBinaryExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeBinaryExpressionPayload(
    const BinaryExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<BinaryExpressionPayload, std::string> decodeBinaryExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<BinaryExpressionPayload, std::string> captureBinaryExpression(
    const ast::Compilation& compilation, const ast::BinaryExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<ast::BinaryExpression*, std::string> restoreBinaryExpression(
    ast::Compilation& compilation, const BinaryExpressionPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
