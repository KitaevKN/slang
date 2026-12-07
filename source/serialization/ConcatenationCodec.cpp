// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConcatenationCodec.h"

namespace slang::serialization::detail {

nonstd::expected<ConcatenationPayload, std::string> captureConcatenation(
    const ast::Compilation& compilation, const ast::Expression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)>
        expressionReference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxOperands, uint64_t maxAttributes) {
    auto snapshot = ConcatenationSnapshotAccess::capture(compilation, expression, maxOperands);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(snapshot->common, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ConcatenationPayload result{std::move(*common), {}, {}};
    for (auto operand : snapshot->operands) {
        auto ref = expressionReference(*operand);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        result.operands.push_back(*ref);
    }
    if (snapshot->count) {
        auto ref = expressionReference(*snapshot->count);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        result.count = *ref;
    }
    if (!validateConcatenationState(result, builtins))
        return nonstd::make_unexpected("invalid concatenation capture references"s);
    return result;
}

nonstd::expected<ast::Expression*, std::string> restoreConcatenation(
    ast::Compilation& compilation, const ConcatenationPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxOperands, uint64_t maxAttributes) {
    if (value.operands.size() > maxOperands || !validateConcatenationState(value, builtins))
        return nonstd::make_unexpected("invalid concatenation restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ConcatenationSnapshot snapshot{std::move(*common), {}, nullptr};
    std::vector<ast::Expression*> operands;
    for (auto ref : value.operands) {
        auto operand = resolveExpression(ref);
        if (!operand)
            return nonstd::make_unexpected("missing concatenation operand"s);
        operands.push_back(operand);
        snapshot.operands.push_back(operand);
    }
    if (value.count.tag != ReferenceTag::Null) {
        snapshot.count = resolveExpression(value.count);
        if (!snapshot.count)
            return nonstd::make_unexpected("missing replication count expression"s);
    }
    return ConcatenationSnapshotAccess::restore(compilation, snapshot, operands, maxOperands);
}

} // namespace slang::serialization::detail
