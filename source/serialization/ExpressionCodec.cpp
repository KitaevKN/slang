// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ExpressionCodec.h"

#include "SlcuWireEnums.h"

#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<ExpressionPayload, std::string> captureExpressionPayload(
    const ExpressionSnapshot& value, const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto kind = WireEnum<ast::ExpressionKind>::encode(value.kind);
    if (!kind || !value.type || value.attributes.size() > maxAttributes)
        return nonstd::make_unexpected("invalid common expression kind, type or limit"s);
    ExpressionPayload result;
    result.kind = *kind;
    auto type = context.symbol(*value.type);
    if (!type)
        return nonstd::make_unexpected(type.error());
    result.type = *type;
    if (value.syntax) {
        auto syntax = context.syntax(*value.syntax);
        if (!syntax)
            return nonstd::make_unexpected(syntax.error());
        if (!syntax->value)
            return nonstd::make_unexpected("missing expression syntax identity"s);
        result.syntax = *syntax;
    }
    auto start = context.location(value.sourceRange.start());
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(value.sourceRange.end());
    if (!end)
        return nonstd::make_unexpected(end.error());
    result.start = *start;
    result.end = *end;
    if (value.constant) {
        auto constant = internValue(*value.constant);
        if (!constant)
            return nonstd::make_unexpected(constant.error());
        if (!constant->value)
            return nonstd::make_unexpected("missing expression constant identity"s);
        result.constant = *constant;
    }
    auto attributes = captureAttributeReferences(value.attributes, context.symbol, maxAttributes);
    if (!attributes)
        return nonstd::make_unexpected(attributes.error());
    result.attributes = std::move(*attributes);
    if (!validateExpressionState(result, builtins))
        return nonstd::make_unexpected("invalid common expression references"s);
    return result;
}

nonstd::expected<ExpressionSnapshot, std::string> restoreExpressionPayload(
    const ExpressionPayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    if (value.attributes.size() > maxAttributes || !validateExpressionState(value, builtins))
        return nonstd::make_unexpected("invalid common expression state or attribute limit"s);
    auto symbol = context.symbol(value.type);
    if (!symbol || !symbol->isType())
        return nonstd::make_unexpected("missing or incorrectly typed expression type"s);
    ExpressionSnapshot result;
    result.kind = *WireEnum<ast::ExpressionKind>::decode(value.kind);
    result.type = &symbol->as<ast::Type>();
    if (value.syntax.value) {
        auto syntax = context.syntax(value.syntax);
        result.syntax = syntax ? syntax->as_if<syntax::ExpressionSyntax>() : nullptr;
        if (!result.syntax)
            return nonstd::make_unexpected("missing or incorrectly typed expression syntax"s);
    }
    auto start = context.location(value.start);
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(value.end);
    if (!end)
        return nonstd::make_unexpected(end.error());
    result.sourceRange = SourceRange(*start, *end);
    if (value.constant.value) {
        result.constant = resolveValue(value.constant);
        if (!result.constant)
            return nonstd::make_unexpected("missing expression constant"s);
    }
    auto attributes = restoreAttributeReferences(value.attributes, context.symbol, maxAttributes);
    if (!attributes)
        return nonstd::make_unexpected(attributes.error());
    result.attributes = std::move(*attributes);
    return result;
}

} // namespace slang::serialization::detail
