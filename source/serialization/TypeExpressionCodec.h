// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionCodec.h"
#include "TypeExpressionSnapshot.h"

namespace slang::serialization::detail {

struct TypeExpressionPayload {
    ExpressionPayload common;
    Reference targetType;
};

SLANG_EXPORT bool validateDataTypeExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateTypeReferenceExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeTypeExpressionPayload(
    const TypeExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<TypeExpressionPayload, std::string> decodeTypeExpressionPayload(
    std::span<const byte> bytes, ast::ExpressionKind kind,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<TypeExpressionPayload, std::string> captureTypeExpression(
    const ast::Compilation& compilation, const ast::Expression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<TypeExpressionSnapshot, std::string> decodeTypeExpressionSnapshot(
    const TypeExpressionPayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
