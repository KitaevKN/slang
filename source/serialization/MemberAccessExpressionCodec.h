// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionCodec.h"
#include "MemberAccessExpressionSnapshot.h"

namespace slang::serialization::detail {

struct MemberAccessExpressionPayload {
    ExpressionPayload common;
    Reference value;
    Reference member;
};

SLANG_EXPORT bool validateMemberAccessExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeMemberAccessExpressionPayload(
    const MemberAccessExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<MemberAccessExpressionPayload, std::string>
decodeMemberAccessExpressionPayload(std::span<const byte> bytes,
                                    std::span<const BuiltinReference> builtins = {},
                                    uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<MemberAccessExpressionPayload, std::string>
captureMemberAccessExpression(
    const ast::Compilation& compilation, const ast::MemberAccessExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)>
        expressionReference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<ast::MemberAccessExpression*, std::string>
restoreMemberAccessExpression(ast::Compilation& compilation,
                              const MemberAccessExpressionPayload& value,
                              const SymbolRestoreContext& context,
                              function_ref<ast::Expression*(const Reference&)> resolveExpression,
                              function_ref<const ConstantValue*(ValueId)> resolveValue,
                              std::span<const BuiltinReference> builtins = {},
                              uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
