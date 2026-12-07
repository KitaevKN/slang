// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "AttributeCodec.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<AttributePayload, std::string> captureAttribute(
    const ast::Compilation& compilation, const ast::AttributeSymbol& attribute,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (attribute.name.size() > maxNameBytes ||
        compilation.getAttributes(attribute).size() > maxAttributes)
        return nonstd::make_unexpected("attribute snapshot exceeds resource limit"s);
    auto common = captureSymbolPayload(SymbolSnapshotAccess::capture(compilation, attribute),
                                       context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto snapshot = AttributeSnapshotAccess::capture(attribute);
    AttributePayload result;
    result.common = std::move(*common);
    auto intern = [&](const ast::Symbol* symbol,
                      Reference& ref) -> nonstd::expected<void, std::string> {
        if (symbol) {
            auto value = context.symbol(*symbol);
            if (!value)
                return nonstd::make_unexpected(value.error());
            if (value->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing attribute context identity"s);
            ref = *value;
        }
        return {};
    };
    if (auto status = intern(snapshot.symbol, result.symbol); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = intern(snapshot.scope ? &snapshot.scope->asSymbol() : nullptr, result.scope);
        !status)
        return nonstd::make_unexpected(status.error());
    auto lookupScope = snapshot.lookupLocation.getScope();
    if (auto status = intern(lookupScope ? &lookupScope->asSymbol() : nullptr, result.lookupScope);
        !status)
        return nonstd::make_unexpected(status.error());
    result.lookupIndex = uint32_t(snapshot.lookupLocation.getIndex());
    if (snapshot.expression) {
        auto syntax = context.syntax(*snapshot.expression);
        if (!syntax)
            return nonstd::make_unexpected(syntax.error());
        if (!syntax->value)
            return nonstd::make_unexpected("missing attribute expression syntax identity"s);
        result.expression = *syntax;
    }
    if (snapshot.value) {
        auto value = internValue(*snapshot.value);
        if (!value)
            return nonstd::make_unexpected(value.error());
        if (!value->value)
            return nonstd::make_unexpected("missing cached attribute value identity"s);
        result.value = *value;
    }
    if (!validateAttributeState(result, builtins))
        return nonstd::make_unexpected("invalid attribute references"s);
    return result;
}

namespace {
nonstd::expected<ast::AttributeSymbol*, std::string> restoreAttributeImpl(
    ast::Compilation& compilation, ast::AttributeSymbol* target, const AttributePayload& value,
    const SymbolRestoreContext& context, function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    if (value.common.attributes.size() > maxAttributes || !validateAttributeState(value, builtins))
        return fail("invalid attribute state or attribute limit");
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    AttributeSnapshot snapshot;
    snapshot.name = std::move(common->name);
    snapshot.location = common->location;
    snapshot.syntax = common->syntax;
    if (value.symbol.tag != ReferenceTag::Null) {
        snapshot.symbol = context.symbol(value.symbol);
        if (!snapshot.symbol)
            return fail("missing attribute symbol context");
    }
    if (value.scope.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.scope);
        if (!symbol || !(snapshot.scope = symbol->as_if<ast::Scope>()))
            return fail("attribute scope reference is not a scope");
    }
    const ast::Scope* lookupScope = nullptr;
    if (value.lookupScope.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.lookupScope);
        if (!symbol || !(lookupScope = symbol->as_if<ast::Scope>()))
            return fail("attribute lookup reference is not a scope");
    }
    snapshot.lookupLocation = ast::LookupLocation(lookupScope, value.lookupIndex);
    if (value.expression.value) {
        auto syntax = context.syntax(value.expression);
        if (!syntax || !(snapshot.expression = syntax->as_if<syntax::ExpressionSyntax>()))
            return fail("attribute expression syntax kind mismatch");
    }
    if (value.value.value) {
        snapshot.value = resolveValue(value.value);
        if (!snapshot.value)
            return fail("missing cached attribute value");
    }
    nonstd::expected<ast::AttributeSymbol*, std::string> restored = target;
    if (target) {
        auto status = AttributeSnapshotAccess::restore(compilation, *target, snapshot);
        if (!status)
            return nonstd::make_unexpected(status.error());
    }
    else
        restored = AttributeSnapshotAccess::restore(compilation, snapshot);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    if (!common->attributes.empty()) {
        auto attributes = compilation.copyFrom(
            std::span<const ast::AttributeSymbol* const>(common->attributes));
        compilation.setAttributes(**restored, attributes);
    }
    return *restored;
}

} // namespace

nonstd::expected<ast::AttributeSymbol*, std::string> restoreAttribute(
    ast::Compilation& compilation, const AttributePayload& value,
    const SymbolRestoreContext& context, function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    return restoreAttributeImpl(compilation, nullptr, value, context, resolveValue, builtins,
                                maxAttributes, maxNameBytes);
}

nonstd::expected<void, std::string> restoreAttribute(
    ast::Compilation& compilation, ast::AttributeSymbol& target, const AttributePayload& value,
    const SymbolRestoreContext& context, function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    auto restored = restoreAttributeImpl(compilation, &target, value, context, resolveValue,
                                         builtins, maxAttributes, maxNameBytes);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    return {};
}

} // namespace slang::serialization::detail
