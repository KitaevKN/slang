// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DeclaredTypeCodec.h"

#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
using Flags = ast::DeclaredTypeFlags;
constexpr Flags flagBits[] = {Flags::InferImplicit,
                              Flags::InitializerCantSeeParent,
                              Flags::InitializerOverridden,
                              Flags::TypeOverridden,
                              Flags::AutomaticInitializer,
                              Flags::TypedefTarget,
                              Flags::NetType,
                              Flags::UserDefinedNetType,
                              Flags::FormalArgMergeVar,
                              Flags::Rand,
                              Flags::DPIReturnType,
                              Flags::DPIArg,
                              Flags::AllowUnboundedLiteral,
                              Flags::RequireSequenceType,
                              Flags::CoverageType,
                              Flags::InterconnectNet,
                              Flags::IfaceOrGenBlkVar,
                              Flags::ImplicitInputNet,
                              Flags::EnumValues,
                              Flags::TypeParamValue};
} // namespace

nonstd::expected<DeclaredTypePayload, std::string> captureDeclaredType(
    const ast::DeclaredType& type, const DeclaredTypeCaptureContext& context) {
    auto snapshot = DeclaredTypeSnapshotAccess::capture(type);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto& saved = *snapshot;
    DeclaredTypePayload result;
    bitmask<Flags> known;
    for (size_t i = 0; i < std::size(flagBits); i++) {
        known |= flagBits[i];
        if (saved.flags.has(flagBits[i]))
            result.flags |= uint32_t(1) << i;
    }
    if (saved.flags.bits() & ~known.bits())
        return nonstd::make_unexpected("unsupported declared type flag"s);
    result.overrideIndex = saved.overrideIndex;
    result.hasLink = saved.hasLink;
    switch (saved.initializerState) {
        case DeclaredTypeSnapshot::InitializerState::Unresolved:
            result.initializerState = DeclaredTypePayload::InitializerState::Unresolved;
            break;
        case DeclaredTypeSnapshot::InitializerState::Absent:
            result.initializerState = DeclaredTypePayload::InitializerState::Absent;
            break;
        case DeclaredTypeSnapshot::InitializerState::Expression:
            result.initializerState = DeclaredTypePayload::InitializerState::Expression;
            break;
    }
    auto intern = [](auto pointer, auto& ref,
                     auto& callback) -> nonstd::expected<void, std::string> {
        if (pointer) {
            auto value = callback(*pointer);
            if (!value)
                return nonstd::make_unexpected(value.error());
            if constexpr (std::is_same_v<std::decay_t<decltype(*value)>, Reference>) {
                if (value->tag == ReferenceTag::Null)
                    return nonstd::make_unexpected("missing declared type object identity"s);
            }
            else if (!value->value)
                return nonstd::make_unexpected("missing declared type syntax identity"s);
            ref = *value;
        }
        return {};
    };
#define INTERN(field, pointer, callback)                                        \
    if (auto status = intern(pointer, result.field, context.callback); !status) \
    return nonstd::make_unexpected(status.error())
    INTERN(parent, saved.parent, symbol);
    INTERN(type, saved.type, symbol);
    INTERN(link, saved.link, declaredType);
    INTERN(initializer, saved.initializer, expression);
    INTERN(dimensions, saved.dimensions, dimensions);
    INTERN(typeSyntax, saved.typeSyntax, syntax);
    INTERN(initializerSyntax, saved.initializerSyntax, syntax);
#undef INTERN
    auto location = context.location(saved.initializerLocation);
    if (!location)
        return nonstd::make_unexpected(location.error());
    result.initializerLocation = *location;
    if (!validateDeclaredTypeState(result, context.builtins))
        return nonstd::make_unexpected("invalid declared type graph reference"s);
    return result;
}

nonstd::expected<DeclaredTypeSnapshot, std::string> decodeDeclaredTypeSnapshot(
    const DeclaredTypePayload& value, const DeclaredTypeRestoreContext& context) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    if (!validateDeclaredTypeState(value, context.builtins))
        return fail("invalid declared type payload state");
    DeclaredTypeSnapshot result;
    result.parent = context.symbol(value.parent);
    if (!result.parent)
        return fail("missing declared type owner");
    if (value.type.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.type);
        if (!symbol || !symbol->isType())
            return fail("declared type reference is not a type");
        result.type = &symbol->as<ast::Type>();
    }
    if (value.link.tag != ReferenceTag::Null) {
        result.link = context.declaredType(value.link);
        if (!result.link)
            return fail("missing declared type link");
    }
    if (value.dimensions.tag != ReferenceTag::Null) {
        result.dimensions = context.dimensions(value.dimensions);
        if (!result.dimensions)
            return fail("missing declared type dimensions");
    }
    if (value.initializer.tag != ReferenceTag::Null) {
        result.initializer = context.expression(value.initializer);
        if (!result.initializer)
            return fail("missing declared type initializer");
    }
    if (value.typeSyntax.value) {
        auto syntax = context.syntax(value.typeSyntax);
        if (!syntax || !(result.typeSyntax = syntax->as_if<syntax::DataTypeSyntax>()))
            return fail("declared type syntax kind mismatch");
    }
    if (value.initializerSyntax.value) {
        auto syntax = context.syntax(value.initializerSyntax);
        if (!syntax || !(result.initializerSyntax = syntax->as_if<syntax::ExpressionSyntax>()))
            return fail("declared initializer syntax kind mismatch");
    }
    auto location = context.location(value.initializerLocation);
    if (!location)
        return nonstd::make_unexpected(location.error());
    result.initializerLocation = *location;
    for (size_t i = 0; i < std::size(flagBits); i++)
        if (value.flags & (uint32_t(1) << i))
            result.flags |= flagBits[i];
    result.hasLink = value.hasLink;
    result.overrideIndex = value.overrideIndex;
    switch (value.initializerState) {
        case DeclaredTypePayload::InitializerState::Unresolved:
            result.initializerState = DeclaredTypeSnapshot::InitializerState::Unresolved;
            break;
        case DeclaredTypePayload::InitializerState::Absent:
            result.initializerState = DeclaredTypeSnapshot::InitializerState::Absent;
            break;
        case DeclaredTypePayload::InitializerState::Expression:
            result.initializerState = DeclaredTypeSnapshot::InitializerState::Expression;
            break;
    }
    return result;
}

} // namespace slang::serialization::detail
