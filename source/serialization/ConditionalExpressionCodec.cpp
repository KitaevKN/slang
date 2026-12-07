// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConditionalExpressionCodec.h"

namespace slang::serialization::detail {

nonstd::expected<ConditionalExpressionPayload, std::string> captureConditionalExpression(
    const ast::Compilation& compilation, const ast::ConditionalExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Pattern&)> patternReference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxConditions) {
    auto snapshot = ConditionalExpressionSnapshotAccess::capture(compilation, expression,
                                                                 maxConditions);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(snapshot->common, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto left = reference(*snapshot->left);
    if (!left)
        return nonstd::make_unexpected(left.error());
    auto right = reference(*snapshot->right);
    if (!right)
        return nonstd::make_unexpected(right.error());
    auto location = context.location(snapshot->opLocation);
    if (!location)
        return nonstd::make_unexpected(location.error());
    ConditionalExpressionPayload result{
        std::move(*common), *left, *right, *location, snapshot->isConst, snapshot->isTrue, {}};
    for (auto& condition : snapshot->conditions) {
        auto expr = reference(*condition.expr);
        if (!expr)
            return nonstd::make_unexpected(expr.error());
        Reference pattern;
        if (condition.pattern) {
            auto ref = patternReference(*condition.pattern);
            if (!ref)
                return nonstd::make_unexpected(ref.error());
            if (ref->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing conditional pattern reference"s);
            pattern = *ref;
        }
        result.conditions.push_back({*expr, pattern});
    }
    if (!validateConditionalExpressionState(result, builtins))
        return nonstd::make_unexpected("invalid conditional expression capture references"s);
    return result;
}

nonstd::expected<ast::ConditionalExpression*, std::string> restoreConditionalExpression(
    ast::Compilation& compilation, const ConditionalExpressionPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ast::Pattern*(const Reference&)> resolvePattern,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxConditions) {
    if (value.conditions.size() > maxConditions ||
        !validateConditionalExpressionState(value, builtins))
        return nonstd::make_unexpected("invalid conditional expression restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto left = resolveExpression(value.left);
    auto right = resolveExpression(value.right);
    if (!left || !right)
        return nonstd::make_unexpected("invalid conditional branch targets"s);
    auto location = context.location(value.opLocation);
    if (!location)
        return nonstd::make_unexpected(location.error());
    ConditionalExpressionSnapshot snapshot{std::move(*common), left,         right, *location,
                                           value.isConst,      value.isTrue, {}};
    for (auto& condition : value.conditions) {
        auto expr = resolveExpression(condition.expression);
        if (!expr)
            return nonstd::make_unexpected("invalid conditional predicate target"s);
        const ast::Pattern* pattern = nullptr;
        if (condition.pattern.tag != ReferenceTag::Null) {
            pattern = resolvePattern(condition.pattern);
            if (!pattern)
                return nonstd::make_unexpected("invalid conditional pattern target"s);
        }
        snapshot.conditions.push_back({expr, pattern});
    }
    return ConditionalExpressionSnapshotAccess::restore(compilation, snapshot, *left, *right,
                                                        maxConditions);
}

} // namespace slang::serialization::detail
