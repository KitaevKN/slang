// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionCodec.h"
#include "TaggedUnionExpressionSnapshot.h"

namespace slang::serialization::detail {

struct TaggedUnionExpressionPayload {
    ExpressionPayload common;
    Reference member;
    Reference value;
};

SLANG_EXPORT bool validateTaggedUnionExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeTaggedUnionExpressionPayload(
    const TaggedUnionExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<TaggedUnionExpressionPayload, std::string>
decodeTaggedUnionExpressionPayload(std::span<const byte> bytes,
                                   std::span<const BuiltinReference> builtins = {},
                                   uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<TaggedUnionExpressionPayload, std::string>
captureTaggedUnionExpression(
    const ast::Compilation& compilation, const ast::TaggedUnionExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)>
        expressionReference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<TaggedUnionExpressionSnapshot, std::string>
decodeTaggedUnionExpressionSnapshot(
    const TaggedUnionExpressionPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
