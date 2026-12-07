// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConversionExpressionCodec.h"

#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

nonstd::expected<ConversionExpressionPayload, std::string> captureConversionExpression(
    const ast::Compilation& compilation, const ast::ConversionExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto snapshot = ConversionExpressionSnapshotAccess::capture(compilation, expression);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(snapshot->common, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto kind = WireEnum<ast::ConversionKind>::encode(snapshot->conversionKind);
    if (!kind)
        return nonstd::make_unexpected("unknown native conversion kind"s);
    auto operand = reference(*snapshot->operand);
    if (!operand)
        return nonstd::make_unexpected(operand.error());
    if (!validateReference(*operand, RecordDomain::Object, false, builtins))
        return nonstd::make_unexpected("invalid conversion operand reference"s);
    auto start = context.location(snapshot->implicitOpRange.start());
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(snapshot->implicitOpRange.end());
    if (!end)
        return nonstd::make_unexpected(end.error());
    return ConversionExpressionPayload{std::move(*common), *kind,  snapshot->isConstCast,
                                       *operand,           *start, *end};
}

nonstd::expected<ast::ConversionExpression*, std::string> restoreConversionExpression(
    ast::Compilation& compilation, const ConversionExpressionPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto kind = WireEnum<ast::ConversionKind>::decode(value.conversionKind);
    if (!kind ||
        WireEnum<ast::ExpressionKind>::decode(value.common.kind) !=
            ast::ExpressionKind::Conversion ||
        !validateReference(value.operand, RecordDomain::Object, false, builtins))
        return nonstd::make_unexpected("invalid conversion expression restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto operand = resolveExpression(value.operand);
    if (!operand)
        return nonstd::make_unexpected("invalid conversion expression operand target"s);
    auto start = context.location(value.implicitOpStart);
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(value.implicitOpEnd);
    if (!end)
        return nonstd::make_unexpected(end.error());
    return ConversionExpressionSnapshotAccess::restore(
        compilation,
        {std::move(*common), *kind, operand, value.isConstCast, SourceRange(*start, *end)},
        *operand);
}

} // namespace slang::serialization::detail
