// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DeclaredTypeSnapshot.h"

#include "slang/ast/Compilation.h"

namespace slang::serialization::detail {

nonstd::expected<DeclaredTypeSnapshot, std::string> DeclaredTypeSnapshotAccess::capture(
    const ast::DeclaredType& type) {
    if (type.evaluating || type.initializer == ast::DeclaredType::BindingInitializer)
        return nonstd::make_unexpected("in-progress declared type is outside RegisteredUnit"s);
    DeclaredTypeSnapshot result;
    result.parent = &type.parent;
    result.type = type.type;
    result.hasLink = type.hasLink;
    if (type.hasLink)
        result.link = type.typeOrLink.link;
    else
        result.typeSyntax = type.typeOrLink.typeSyntax;
    result.dimensions = type.dimensions;
    if (type.initializer == ast::DeclaredType::NoInitializer)
        result.initializerState = DeclaredTypeSnapshot::InitializerState::Absent;
    else if (type.initializer) {
        result.initializerState = DeclaredTypeSnapshot::InitializerState::Expression;
        result.initializer = type.initializer;
    }
    result.initializerSyntax = type.initializerSyntax;
    result.initializerLocation = type.initializerLocation;
    result.flags = type.flags;
    result.overrideIndex = type.overrideIndex;
    return result;
}

nonstd::expected<void, std::string> DeclaredTypeSnapshotAccess::restore(
    ast::DeclaredType& type, const DeclaredTypeSnapshot& snapshot) {
    if (snapshot.parent != &type.parent || snapshot.overrideIndex >= (1u << 30) ||
        (snapshot.flags.bits() & ~get_enum_mask(ast::DeclaredTypeFlags{})) ||
        (snapshot.hasLink ? snapshot.typeSyntax != nullptr || !snapshot.link
                          : snapshot.link != nullptr) ||
        snapshot.link == &type)
        return nonstd::make_unexpected("invalid declared type state"s);
    if (type.evaluating || type.type || type.hasLink || type.typeOrLink.typeSyntax ||
        type.dimensions || type.initializer || type.initializerSyntax)
        return nonstd::make_unexpected("declared type restore target is not empty"s);
    if (auto parent = type.parent.getParentScope()) {
        if (parent->getCompilation().isFrozen())
            return nonstd::make_unexpected("declared type restore target is frozen"s);
    }
    const ast::Expression* initializer;
    switch (snapshot.initializerState) {
        case DeclaredTypeSnapshot::InitializerState::Unresolved:
            if (snapshot.initializer)
                return nonstd::make_unexpected("unexpected unresolved initializer edge"s);
            initializer = nullptr;
            break;
        case DeclaredTypeSnapshot::InitializerState::Absent:
            if (snapshot.initializer)
                return nonstd::make_unexpected("unexpected absent initializer edge"s);
            initializer = ast::DeclaredType::NoInitializer;
            break;
        case DeclaredTypeSnapshot::InitializerState::Expression:
            if (!snapshot.initializer || snapshot.initializer == ast::DeclaredType::NoInitializer ||
                snapshot.initializer == ast::DeclaredType::BindingInitializer)
                return nonstd::make_unexpected("invalid bound initializer edge"s);
            initializer = snapshot.initializer;
            break;
        default:
            return nonstd::make_unexpected("unknown initializer state"s);
    }
    type.type = snapshot.type;
    type.hasLink = snapshot.hasLink;
    if (snapshot.hasLink)
        type.typeOrLink.link = snapshot.link;
    else
        type.typeOrLink.typeSyntax = snapshot.typeSyntax;
    type.dimensions = snapshot.dimensions;
    type.initializer = initializer;
    type.initializerSyntax = snapshot.initializerSyntax;
    type.initializerLocation = snapshot.initializerLocation;
    type.flags = snapshot.flags;
    type.overrideIndex = snapshot.overrideIndex;
    return {};
}

} // namespace slang::serialization::detail
