// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionCodec.h"

namespace slang::serialization::detail {

struct InvalidExpressionPayload {
    ExpressionPayload common;
    Reference child;
};

struct InvalidExpressionSnapshot {
    ExpressionSnapshot common;
    const ast::Expression* child = nullptr;
};

SLANG_EXPORT bool validateInvalidExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeInvalidExpressionPayload(
    const InvalidExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<InvalidExpressionPayload, std::string> decodeInvalidExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<InvalidExpressionPayload, std::string> captureInvalidExpression(
    const ast::Compilation& compilation, const ast::InvalidExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<InvalidExpressionSnapshot, std::string>
decodeInvalidExpressionSnapshot(
    const InvalidExpressionPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
