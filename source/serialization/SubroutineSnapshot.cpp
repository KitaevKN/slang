// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SubroutineSnapshot.h"

#include "DeclaredTypeSnapshot.h"
#include "MethodFlagsCodec.h"

#include "slang/ast/symbols/BlockSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {
namespace {
bool withinLimits(size_t attributes, size_t arguments, size_t blocks, uint64_t budget) {
    if (attributes > budget)
        return false;
    budget -= attributes;
    if (arguments > budget)
        return false;
    return blocks <= budget - arguments;
}
} // namespace

nonstd::expected<SubroutineSnapshot, std::string> SubroutineSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::SubroutineSymbol& subroutine,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    if (&subroutine.getCompilation() != &compilation || subroutine.isConstructing ||
        subroutine.name.size() > maxNameBytes ||
        !withinLimits(compilation.getAttributes(subroutine).size(), subroutine.arguments.size(),
                      subroutine.blocks.size(), maxEntries))
        return nonstd::make_unexpected("invalid subroutine capture state or limit"s);
    auto type = DeclaredTypeSnapshotAccess::capture(subroutine.declaredReturnType);
    if (!type)
        return nonstd::make_unexpected(type.error());
    SubroutineSnapshot result;
    result.common = SymbolSnapshotAccess::capture(compilation, subroutine);
    result.defaultLifetime = subroutine.defaultLifetime;
    result.subroutineKind = subroutine.subroutineKind;
    result.visibility = subroutine.visibility;
    result.flags = subroutine.flags;
    result.outOfBlockIndex = uint32_t(subroutine.outOfBlockIndex);
    result.returnVariable = subroutine.returnValVar;
    result.thisVariable = subroutine.thisVar;
    result.arguments.assign(subroutine.arguments.begin(), subroutine.arguments.end());
    result.blocks.assign(subroutine.blocks.begin(), subroutine.blocks.end());
    result.body = subroutine.stmt;
    result.overrides = subroutine.overrides;
    result.prototype = subroutine.prototype;
    result.hasOutputArguments = subroutine.cachedHasOutputArgs;
    return result;
}

nonstd::expected<ast::SubroutineSymbol*, std::string> SubroutineSnapshotAccess::restore(
    ast::Compilation& compilation, const SubroutineSnapshot& snapshot, uint64_t maxEntries,
    uint64_t maxNameBytes) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore a subroutine into a frozen compilation"s);
    auto subroutine = compilation.emplace<ast::SubroutineSymbol>(compilation, "",
                                                                 snapshot.common.location,
                                                                 ast::VariableLifetime::Static,
                                                                 ast::SubroutineKind::Function);
    auto status = restore(compilation, *subroutine, snapshot, maxEntries, maxNameBytes);
    if (!status)
        return nonstd::make_unexpected(status.error());
    return subroutine;
}

nonstd::expected<void, std::string> SubroutineSnapshotAccess::restore(
    ast::Compilation& compilation, ast::SubroutineSymbol& subroutine,
    const SubroutineSnapshot& snapshot, uint64_t maxEntries, uint64_t maxNameBytes) {
    using namespace ast;
    if (compilation.isFrozen() || &subroutine.getCompilation() != &compilation ||
        snapshot.common.kind != SymbolKind::Subroutine ||
        snapshot.common.name.size() > maxNameBytes ||
        !withinLimits(snapshot.common.attributes.size(), snapshot.arguments.size(),
                      snapshot.blocks.size(), maxEntries) ||
        subroutine.getFirstMember() || subroutine.stmt || subroutine.isConstructing ||
        !subroutine.arguments.empty() || !subroutine.blocks.empty() ||
        subroutine.cachedHasOutputArgs.has_value() || subroutine.overrides ||
        subroutine.prototype || subroutine.returnValVar || subroutine.thisVar ||
        snapshot.overrides == &subroutine || !encodeMethodFlags(snapshot.flags) ||
        (snapshot.defaultLifetime != VariableLifetime::Automatic &&
         snapshot.defaultLifetime != VariableLifetime::Static) ||
        (snapshot.subroutineKind != SubroutineKind::Function &&
         snapshot.subroutineKind != SubroutineKind::Task) ||
        (snapshot.visibility != Visibility::Public &&
         snapshot.visibility != Visibility::Protected && snapshot.visibility != Visibility::Local))
        return nonstd::make_unexpected("invalid subroutine restore state or target"s);
    auto isForeign = [&](const Symbol* symbol) {
        if (symbol) {
            if (auto scope = symbol->as_if<Scope>())
                return &scope->getCompilation() != &compilation;
            if (auto parent = symbol->getParentScope())
                return &parent->getCompilation() != &compilation;
        }
        return false;
    };
    if (isForeign(snapshot.returnVariable) || isForeign(snapshot.thisVariable) ||
        isForeign(snapshot.overrides) || isForeign(snapshot.prototype))
        return nonstd::make_unexpected("foreign subroutine reference"s);
    for (auto argument : snapshot.arguments)
        if (!argument || isForeign(argument))
            return nonstd::make_unexpected("invalid subroutine argument reference"s);
    for (auto block : snapshot.blocks)
        if (!block || isForeign(block))
            return nonstd::make_unexpected("invalid subroutine block reference"s);
    auto common = SymbolSnapshotAccess::restore(compilation, subroutine, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    subroutine.defaultLifetime = snapshot.defaultLifetime;
    subroutine.subroutineKind = snapshot.subroutineKind;
    subroutine.visibility = snapshot.visibility;
    subroutine.flags = snapshot.flags;
    subroutine.outOfBlockIndex = SymbolIndex(snapshot.outOfBlockIndex);
    subroutine.returnValVar = snapshot.returnVariable;
    subroutine.thisVar = snapshot.thisVariable;
    subroutine.arguments = compilation.copyFrom(
        std::span<const FormalArgumentSymbol* const>(snapshot.arguments));
    subroutine.blocks = compilation.copyFrom(
        std::span<const StatementBlockSymbol* const>(snapshot.blocks));
    subroutine.stmt = snapshot.body;
    subroutine.overrides = snapshot.overrides;
    subroutine.prototype = snapshot.prototype;
    subroutine.cachedHasOutputArgs = snapshot.hasOutputArguments;
    return {};
}

} // namespace slang::serialization::detail
