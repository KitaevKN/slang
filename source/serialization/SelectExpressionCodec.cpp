// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SelectExpressionCodec.h"

#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

nonstd::expected<SelectExpressionPayload, std::string> captureSelectExpression(
    const ast::Compilation& compilation, const ast::Expression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)>
        expressionReference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto snapshot = SelectExpressionSnapshotAccess::capture(compilation, expression);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(snapshot->common, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    SelectExpressionPayload result;
    result.common = std::move(*common);
    result.warned = snapshot->warned;
    if (snapshot->common.kind == ast::ExpressionKind::RangeSelect) {
        auto kind = WireEnum<ast::RangeSelectionKind>::encode(snapshot->selectionKind);
        if (!kind)
            return nonstd::make_unexpected("invalid range selection kind"s);
        result.selectionKind = *kind;
    }
    const ast::Expression* children[]{snapshot->value, snapshot->left, snapshot->right};
    Reference* references[]{&result.value, &result.left, &result.right};
    for (size_t i = 0; i < std::size(children); i++) {
        if (!children[i])
            continue;
        auto ref = expressionReference(*children[i]);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        *references[i] = *ref;
    }
    if (!validateSelectExpressionState(result, builtins))
        return nonstd::make_unexpected("invalid select expression capture references"s);
    return result;
}

nonstd::expected<ast::Expression*, std::string> restoreSelectExpression(
    ast::Compilation& compilation, const SelectExpressionPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    if (!validateSelectExpressionState(value, builtins))
        return nonstd::make_unexpected("invalid select expression restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    SelectExpressionSnapshot snapshot;
    snapshot.common = std::move(*common);
    snapshot.warned = value.warned;
    auto operand = resolveExpression(value.value);
    snapshot.value = operand;
    snapshot.left = resolveExpression(value.left);
    if (!operand || !snapshot.left)
        return nonstd::make_unexpected("missing select expression child"s);
    if (snapshot.common.kind == ast::ExpressionKind::RangeSelect) {
        snapshot.selectionKind = *WireEnum<ast::RangeSelectionKind>::decode(value.selectionKind);
        snapshot.right = resolveExpression(value.right);
        if (!snapshot.right)
            return nonstd::make_unexpected("missing range expression bound"s);
    }
    return SelectExpressionSnapshotAccess::restore(compilation, snapshot, *operand);
}

} // namespace slang::serialization::detail
