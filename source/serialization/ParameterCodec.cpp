// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ParameterCodec.h"

#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<ParameterPayload, std::string> captureParameter(
    const ParameterSnapshot& value, const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> internExpression,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (value.name.size() > maxNameBytes || value.attributes.size() > maxAttributes)
        return nonstd::make_unexpected("parameter declaration exceeds resource limit"s);
    ParameterPayload result;
    auto name = context.string(value.name);
    if (!name)
        return nonstd::make_unexpected(name.error());
    auto location = context.location(value.location);
    if (!location)
        return nonstd::make_unexpected(location.error());
    result.name = *name;
    result.location = *location;
    result.isLocal = value.isLocal;
    result.isPort = value.isPort;
    auto internSyntax = [&](const syntax::SyntaxNode* node,
                            SyntaxId& target) -> nonstd::expected<void, std::string> {
        if (!node)
            return nonstd::make_unexpected("missing parameter syntax"s);
        auto id = context.syntax(*node);
        if (!id)
            return nonstd::make_unexpected(id.error());
        if (!id->value)
            return nonstd::make_unexpected("missing parameter syntax identity"s);
        target = *id;
        return {};
    };
    auto status = std::visit(
        [&](auto& active) -> nonstd::expected<void, std::string> {
            using T = std::decay_t<decltype(active)>;
            if constexpr (std::is_same_v<T, ParameterSnapshot::SyntaxValue> ||
                          std::is_same_v<T, ParameterSnapshot::SyntaxType>) {
                result.kind = std::is_same_v<T, ParameterSnapshot::SyntaxValue>
                                  ? ParameterPayload::Kind::SyntaxValue
                                  : ParameterPayload::Kind::SyntaxType;
                if (auto status = internSyntax(active.syntax, result.syntax); !status)
                    return status;
                return internSyntax(active.declaration, result.declaration);
            }
            else {
                result.kind = std::is_same_v<T, ParameterSnapshot::GivenValue>
                                  ? ParameterPayload::Kind::GivenValue
                                  : ParameterPayload::Kind::GivenType;
                if (active.type) {
                    auto ref = context.symbol(*active.type);
                    if (!ref)
                        return nonstd::make_unexpected(ref.error());
                    if (ref->tag == ReferenceTag::Null)
                        return nonstd::make_unexpected("missing parameter type identity"s);
                    result.type = *ref;
                }
                if constexpr (std::is_same_v<T, ParameterSnapshot::GivenValue>) {
                    if (active.initializer) {
                        auto ref = internExpression(*active.initializer);
                        if (!ref)
                            return nonstd::make_unexpected(ref.error());
                        if (ref->tag == ReferenceTag::Null)
                            return nonstd::make_unexpected(
                                "missing parameter initializer identity"s);
                        result.initializer = *ref;
                    }
                }
                return {};
            }
        },
        value.value);
    if (!status)
        return nonstd::make_unexpected(status.error());
    for (auto attribute : value.attributes) {
        SyntaxId id;
        if (auto status = internSyntax(attribute, id); !status)
            return nonstd::make_unexpected(status.error());
        result.attributes.push_back(id);
    }
    if (!validateParameterState(result, builtins))
        return nonstd::make_unexpected("invalid parameter declaration references"s);
    return result;
}

nonstd::expected<ParameterSnapshot, std::string> restoreParameter(
    const ParameterPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> resolveExpression,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (value.attributes.size() > maxAttributes || !validateParameterState(value, builtins))
        return nonstd::make_unexpected("invalid parameter declaration state or limit"s);
    auto name = context.string(value.name);
    if (!name)
        return nonstd::make_unexpected(name.error());
    if (name->size() > maxNameBytes)
        return nonstd::make_unexpected("parameter name exceeds resource limit"s);
    auto location = context.location(value.location);
    if (!location)
        return nonstd::make_unexpected(location.error());
    ParameterSnapshot result;
    result.name = *name;
    result.location = *location;
    result.isLocal = value.isLocal;
    result.isPort = value.isPort;
    if (value.kind == ParameterPayload::Kind::SyntaxValue ||
        value.kind == ParameterPayload::Kind::SyntaxType) {
        auto syntax = context.syntax(value.syntax);
        auto declaration = context.syntax(value.declaration);
        if (!syntax || !declaration)
            return nonstd::make_unexpected("missing parameter declaration syntax"s);
        if (value.kind == ParameterPayload::Kind::SyntaxValue) {
            auto node = syntax->as_if<syntax::ParameterDeclarationSyntax>();
            auto decl = declaration->as_if<syntax::DeclaratorSyntax>();
            if (!node || !decl)
                return nonstd::make_unexpected("value parameter syntax kind mismatch"s);
            result.value = ParameterSnapshot::SyntaxValue{node, decl};
        }
        else {
            auto node = syntax->as_if<syntax::TypeParameterDeclarationSyntax>();
            auto decl = declaration->as_if<syntax::TypeAssignmentSyntax>();
            if (!node || !decl)
                return nonstd::make_unexpected("type parameter syntax kind mismatch"s);
            result.value = ParameterSnapshot::SyntaxType{node, decl};
        }
    }
    else {
        const ast::Type* type = nullptr;
        if (value.type.tag != ReferenceTag::Null) {
            auto symbol = context.symbol(value.type);
            if (!symbol || !symbol->isType())
                return nonstd::make_unexpected("parameter type reference is not a type"s);
            type = &symbol->as<ast::Type>();
        }
        if (value.kind == ParameterPayload::Kind::GivenValue) {
            const ast::Expression* initializer = nullptr;
            if (value.initializer.tag != ReferenceTag::Null) {
                initializer = resolveExpression(value.initializer);
                if (!initializer)
                    return nonstd::make_unexpected("missing parameter initializer"s);
            }
            result.value = ParameterSnapshot::GivenValue{type, initializer};
        }
        else
            result.value = ParameterSnapshot::GivenType{type};
    }
    for (auto id : value.attributes) {
        auto syntax = context.syntax(id);
        auto attr = syntax ? syntax->as_if<syntax::AttributeInstanceSyntax>() : nullptr;
        if (!attr)
            return nonstd::make_unexpected("parameter attribute syntax kind mismatch"s);
        result.attributes.push_back(attr);
    }
    return result;
}

} // namespace slang::serialization::detail
