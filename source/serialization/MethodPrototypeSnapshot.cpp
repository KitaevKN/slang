// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "MethodPrototypeSnapshot.h"

#include "DeclaredTypeSnapshot.h"
#include "MethodFlagsCodec.h"

#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<MethodPrototypeSnapshot, std::string> MethodPrototypeSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::MethodPrototypeSymbol& prototype,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    if (&prototype.getCompilation() != &compilation || prototype.name.size() > maxNameBytes ||
        prototype.arguments.size() > maxEntries ||
        compilation.getAttributes(prototype).size() > maxEntries - prototype.arguments.size())
        return nonstd::make_unexpected("invalid method prototype capture state or limit"s);
    auto budget = maxEntries - prototype.arguments.size() -
                  compilation.getAttributes(prototype).size();
    for (auto node = prototype.firstExternImpl; node; node = node->getNextImpl()) {
        if (!budget)
            return nonstd::make_unexpected("external method implementation limit exceeded"s);
        budget--;
    }
    auto declared = DeclaredTypeSnapshotAccess::capture(prototype.declaredReturnType);
    if (!declared)
        return nonstd::make_unexpected(declared.error());
    MethodPrototypeSnapshot result;
    result.common = SymbolSnapshotAccess::capture(compilation, prototype);
    result.subroutineKind = prototype.subroutineKind;
    result.visibility = prototype.visibility;
    result.flags = prototype.flags;
    result.arguments.assign(prototype.arguments.begin(), prototype.arguments.end());
    result.subroutine = prototype.subroutine;
    result.overrides = prototype.overrides;
    result.needsMatchCheck = prototype.needsMatchCheck;
    for (auto node = prototype.firstExternImpl; node; node = node->getNextImpl())
        result.externImplementations.push_back(node->impl.get());
    return result;
}

nonstd::expected<ast::MethodPrototypeSymbol*, std::string> MethodPrototypeSnapshotAccess::restore(
    ast::Compilation& compilation, const MethodPrototypeSnapshot& snapshot, uint64_t maxEntries,
    uint64_t maxNameBytes) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore a prototype into a frozen compilation"s);
    auto prototype = compilation.emplace<ast::MethodPrototypeSymbol>(
        compilation, "", snapshot.common.location, ast::SubroutineKind::Function,
        ast::Visibility::Public, ast::MethodFlags::None);
    auto status = restore(compilation, *prototype, snapshot, maxEntries, maxNameBytes);
    if (!status)
        return nonstd::make_unexpected(status.error());
    return prototype;
}

nonstd::expected<void, std::string> MethodPrototypeSnapshotAccess::restore(
    ast::Compilation& compilation, ast::MethodPrototypeSymbol& prototype,
    const MethodPrototypeSnapshot& snapshot, uint64_t maxEntries, uint64_t maxNameBytes) {
    using namespace ast;
    using namespace syntax;
    if (compilation.isFrozen() || &prototype.getCompilation() != &compilation ||
        snapshot.common.kind != SymbolKind::MethodPrototype ||
        snapshot.common.name.size() > maxNameBytes || snapshot.arguments.size() > maxEntries ||
        snapshot.externImplementations.size() > maxEntries - snapshot.arguments.size() ||
        snapshot.common.attributes.size() >
            maxEntries - snapshot.arguments.size() - snapshot.externImplementations.size() ||
        prototype.getFirstMember() || !prototype.arguments.empty() ||
        prototype.subroutine.has_value() || prototype.overrides || prototype.needsMatchCheck ||
        prototype.firstExternImpl || snapshot.overrides == &prototype ||
        !encodeMethodFlags(snapshot.flags) ||
        (snapshot.subroutineKind != SubroutineKind::Function &&
         snapshot.subroutineKind != SubroutineKind::Task) ||
        (snapshot.visibility != Visibility::Public &&
         snapshot.visibility != Visibility::Protected &&
         snapshot.visibility != Visibility::Local) ||
        (snapshot.needsMatchCheck && (!snapshot.subroutine || !*snapshot.subroutine)))
        return nonstd::make_unexpected("invalid method prototype restore state or target"s);
    if (auto node = snapshot.common.syntax; node &&
                                            node->kind != SyntaxKind::ClassMethodPrototype &&
                                            node->kind != SyntaxKind::ModportSubroutinePort &&
                                            node->kind != SyntaxKind::ModportNamedPort &&
                                            node->kind != SyntaxKind::ExternInterfaceMethod)
        return nonstd::make_unexpected("invalid method prototype syntax"s);
    auto isForeign = [&](const Symbol* symbol) {
        if (symbol) {
            if (auto scope = symbol->as_if<Scope>())
                return &scope->getCompilation() != &compilation;
            if (auto parent = symbol->getParentScope())
                return &parent->getCompilation() != &compilation;
        }
        return false;
    };
    if ((snapshot.subroutine && isForeign(*snapshot.subroutine)) || isForeign(snapshot.overrides) ||
        (snapshot.overrides && snapshot.overrides->kind != SymbolKind::Subroutine &&
         snapshot.overrides->kind != SymbolKind::MethodPrototype))
        return nonstd::make_unexpected("invalid method prototype override or cached method"s);
    for (auto argument : snapshot.arguments)
        if (!argument || isForeign(argument))
            return nonstd::make_unexpected("invalid method prototype argument"s);
    for (auto impl : snapshot.externImplementations)
        if (!impl || isForeign(impl))
            return nonstd::make_unexpected("invalid external method implementation"s);
    auto common = SymbolSnapshotAccess::restore(compilation, prototype, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    prototype.subroutineKind = snapshot.subroutineKind;
    prototype.visibility = snapshot.visibility;
    prototype.flags = snapshot.flags;
    prototype.arguments = compilation.copyFrom(
        std::span<const FormalArgumentSymbol* const>(snapshot.arguments));
    prototype.subroutine = snapshot.subroutine;
    prototype.overrides = snapshot.overrides;
    prototype.needsMatchCheck = snapshot.needsMatchCheck;
    for (auto it = snapshot.externImplementations.rbegin();
         it != snapshot.externImplementations.rend(); ++it)
        prototype.addExternImpl(**it);
    return {};
}

} // namespace slang::serialization::detail
