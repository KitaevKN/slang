// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PatternCodec.h"

#include "SlcuWireEnums.h"

#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {

nonstd::expected<PatternPayload, std::string> capturePattern(
    const ast::Pattern& pattern, const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)>
        expressionReference,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Pattern&)> patternReference,
    std::span<const BuiltinReference> builtins, uint64_t maxFields) {
    auto snapshot = PatternSnapshotAccess::capture(pattern, maxFields);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto kind = WireEnum<ast::PatternKind>::encode(snapshot->kind);
    if (!kind)
        return nonstd::make_unexpected("unknown native pattern kind"s);
    PatternPayload result;
    result.common.kind = *kind;
    if (snapshot->syntax) {
        auto syntax = context.syntax(*snapshot->syntax);
        if (!syntax)
            return nonstd::make_unexpected(syntax.error());
        if (!syntax->value)
            return nonstd::make_unexpected("missing pattern syntax reference"s);
        result.common.syntax = *syntax;
    }
    auto start = context.location(snapshot->sourceRange.start());
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(snapshot->sourceRange.end());
    if (!end)
        return nonstd::make_unexpected(end.error());
    result.common.start = *start;
    result.common.end = *end;
    auto childReference =
        [&](const ast::Pattern* child) -> nonstd::expected<Reference, std::string> {
        if (!child)
            return Reference{};
        auto ref = patternReference(*child);
        if (ref && ref->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing child pattern reference"s);
        return ref;
    };
    if (auto state = std::get_if<PatternSnapshot::Invalid>(&snapshot->value)) {
        auto ref = childReference(state->child);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        result.child = *ref;
    }
    else if (auto state = std::get_if<PatternSnapshot::Constant>(&snapshot->value)) {
        auto ref = expressionReference(*state->expression);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        result.expression = *ref;
    }
    else if (auto state = std::get_if<PatternSnapshot::Variable>(&snapshot->value)) {
        auto ref = context.symbol(*state->variable);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        result.symbol = *ref;
    }
    else if (auto state = std::get_if<PatternSnapshot::Tagged>(&snapshot->value)) {
        auto symbol = context.symbol(*state->member);
        if (!symbol)
            return nonstd::make_unexpected(symbol.error());
        auto child = childReference(state->pattern);
        if (!child)
            return nonstd::make_unexpected(child.error());
        result.symbol = *symbol;
        result.child = *child;
    }
    else if (auto state = std::get_if<PatternSnapshot::Structure>(&snapshot->value)) {
        for (auto& field : *state) {
            auto symbol = context.symbol(*field.field);
            if (!symbol)
                return nonstd::make_unexpected(symbol.error());
            auto child = childReference(field.pattern.get());
            if (!child)
                return nonstd::make_unexpected(child.error());
            result.fields.push_back({*symbol, *child});
        }
    }
    if (!validatePatternState(result, builtins))
        return nonstd::make_unexpected("invalid pattern capture references"s);
    return result;
}

nonstd::expected<PatternSnapshot, std::string> decodePatternSnapshot(
    const PatternPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ast::Pattern*(const Reference&)> resolvePattern,
    std::span<const BuiltinReference> builtins, uint64_t maxFields) {
    if (value.fields.size() > maxFields || !validatePatternState(value, builtins))
        return nonstd::make_unexpected("invalid pattern restore state"s);
    PatternSnapshot result;
    result.kind = *WireEnum<ast::PatternKind>::decode(value.common.kind);
    if (value.common.syntax.value) {
        result.syntax = context.syntax(value.common.syntax);
        if (!result.syntax)
            return nonstd::make_unexpected("missing pattern syntax target"s);
    }
    auto start = context.location(value.common.start);
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(value.common.end);
    if (!end)
        return nonstd::make_unexpected(end.error());
    result.sourceRange = SourceRange(*start, *end);
    const ast::Pattern* child = nullptr;
    if (value.child.tag != ReferenceTag::Null) {
        child = resolvePattern(value.child);
        if (!child)
            return nonstd::make_unexpected("missing child pattern target"s);
    }
    switch (result.kind) {
        case ast::PatternKind::Invalid:
            result.value = PatternSnapshot::Invalid{child};
            break;
        case ast::PatternKind::Wildcard:
            result.value = std::monostate{};
            break;
        case ast::PatternKind::Constant: {
            auto expression = resolveExpression(value.expression);
            if (!expression)
                return nonstd::make_unexpected("missing constant pattern expression"s);
            result.value = PatternSnapshot::Constant{expression};
            break;
        }
        case ast::PatternKind::Variable: {
            auto symbol = context.symbol(value.symbol);
            auto variable = symbol ? symbol->as_if<ast::PatternVarSymbol>() : nullptr;
            if (!variable)
                return nonstd::make_unexpected("pattern target is not a pattern variable"s);
            result.value = PatternSnapshot::Variable{variable};
            break;
        }
        case ast::PatternKind::Tagged: {
            auto symbol = context.symbol(value.symbol);
            auto field = symbol ? symbol->as_if<ast::FieldSymbol>() : nullptr;
            if (!field)
                return nonstd::make_unexpected("tagged pattern target is not a field"s);
            result.value = PatternSnapshot::Tagged{field, child};
            break;
        }
        case ast::PatternKind::Structure: {
            PatternSnapshot::Structure fields;
            for (auto& item : value.fields) {
                auto symbol = context.symbol(item.symbol);
                auto field = symbol ? symbol->as_if<ast::FieldSymbol>() : nullptr;
                auto pattern = resolvePattern(item.pattern);
                if (!field || !pattern)
                    return nonstd::make_unexpected("invalid structure pattern targets"s);
                fields.push_back({field, pattern});
            }
            result.value = std::move(fields);
            break;
        }
        default:
            return nonstd::make_unexpected("unknown pattern kind"s);
    }
    return result;
}

} // namespace slang::serialization::detail
