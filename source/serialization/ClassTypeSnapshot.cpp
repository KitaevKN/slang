// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ClassTypeSnapshot.h"

#include "slang/ast/symbols/SubroutineSymbols.h"
#include "slang/ast/types/AllTypes.h"
#include "slang/syntax/AllSyntax.h"
namespace slang::serialization::detail {
namespace {
bool withinBudget(size_t attributes, size_t parameters, size_t implemented, size_t declared,
                  uint64_t budget) {
    for (auto size : {attributes, parameters, implemented, declared}) {
        if (size > budget)
            return false;
        budget -= size;
    }
    return true;
}
bool owned(const ast::Compilation& compilation, const ast::Symbol* symbol) {
    if (!symbol)
        return true;
    if (auto scope = symbol->as_if<ast::Scope>(); scope && &scope->getCompilation() != &compilation)
        return false;
    auto parent = symbol->getParentScope();
    return !parent || &parent->getCompilation() == &compilation;
}
} // namespace
nonstd::expected<ClassTypeSnapshot, std::string> ClassTypeSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::ClassType& type, uint64_t maxEntries,
    uint64_t maxNameBytes) {
    if (&type.getCompilation() != &compilation || type.resolvingBaseClass ||
        type.name.size() > maxNameBytes ||
        !withinBudget(compilation.getAttributes(type).size(), type.genericParameters.size(),
                      type.implementsIfaces.size(), type.declaredIfaces.size(), maxEntries))
        return nonstd::make_unexpected("invalid class capture state or limit"s);
    auto common = TypeSnapshotAccess::capture(compilation, type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ClassTypeSnapshot result;
    result.type = std::move(*common);
    result.genericClass = type.genericClass;
    result.genericParameters.assign(type.genericParameters.begin(), type.genericParameters.end());
    result.thisVar = type.thisVar;
    result.isAbstract = type.isAbstract;
    result.isInterface = type.isInterface;
    result.isFinal = type.isFinal;
    result.isUninstantiated = type.isUninstantiated;
    result.baseClass = type.baseClass;
    result.baseConstructor = type.baseConstructor;
    result.firstForward = type.firstForward;
    result.implementsIfaces.assign(type.implementsIfaces.begin(), type.implementsIfaces.end());
    result.declaredIfaces.assign(type.declaredIfaces.begin(), type.declaredIfaces.end());
    result.baseConstructorCall = type.baseConstructorCall;
    result.cachedBitstreamWidth = type.cachedBitstreamWidth;
    result.cachedHasCycles = type.cachedHasCycles;
    result.specializationDepth = type.specializationDepth;
    result.headerIndex = uint32_t(type.headerIndex);
    return result;
}
nonstd::expected<void, std::string> ClassTypeSnapshotAccess::restore(
    ast::Compilation& compilation, ast::ClassType& type, const ClassTypeSnapshot& snapshot,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    using namespace ast;
    if (compilation.isFrozen() || &type.getCompilation() != &compilation ||
        snapshot.type.common.kind != SymbolKind::ClassType ||
        snapshot.type.common.name.size() > maxNameBytes ||
        !withinBudget(snapshot.type.common.attributes.size(), snapshot.genericParameters.size(),
                      snapshot.implementsIfaces.size(), snapshot.declaredIfaces.size(),
                      maxEntries) ||
        type.getFirstMember() || type.genericClass || !type.genericParameters.empty() ||
        type.thisVar || type.isAbstract || type.isInterface || type.isFinal ||
        type.isUninstantiated || type.baseClass || type.baseConstructor || type.firstForward ||
        !type.implementsIfaces.empty() || !type.declaredIfaces.empty() ||
        type.baseConstructorCall || type.cachedBitstreamWidth || type.cachedHasCycles ||
        type.specializationDepth || type.resolvingBaseClass || uint32_t(type.headerIndex))
        return nonstd::make_unexpected("invalid class restore state or target"s);
    if (auto syntax = snapshot.type.common.syntax;
        syntax && syntax->kind != syntax::SyntaxKind::ClassDeclaration)
        return nonstd::make_unexpected("invalid class declaration syntax"s);
    if (!owned(compilation, snapshot.genericClass) || !owned(compilation, snapshot.thisVar) ||
        !owned(compilation, snapshot.baseClass) || !owned(compilation, snapshot.baseConstructor) ||
        !owned(compilation, snapshot.firstForward))
        return nonstd::make_unexpected("foreign class reference"s);
    if (snapshot.baseClass &&
        (snapshot.baseClass == &type || (snapshot.baseClass->kind != SymbolKind::ClassType &&
                                         snapshot.baseClass->kind != SymbolKind::ErrorType)))
        return nonstd::make_unexpected("invalid class base type"s);
    if (snapshot.baseConstructor && snapshot.baseConstructor->kind != SymbolKind::Subroutine)
        return nonstd::make_unexpected("invalid class base constructor"s);
    for (auto parameter : snapshot.genericParameters)
        if (!parameter || !owned(compilation, parameter))
            return nonstd::make_unexpected("invalid class generic parameter"s);
    for (auto list : {&snapshot.implementsIfaces, &snapshot.declaredIfaces})
        for (auto iface : *list)
            if (!iface || iface == &type || iface->kind != SymbolKind::ClassType ||
                !owned(compilation, iface))
                return nonstd::make_unexpected("invalid class interface reference"s);
    auto common = TypeSnapshotAccess::restore(compilation, type, snapshot.type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    type.genericClass = snapshot.genericClass;
    type.genericParameters = compilation.copyFrom(
        std::span<const Symbol* const>(snapshot.genericParameters));
    type.thisVar = snapshot.thisVar;
    type.isAbstract = snapshot.isAbstract;
    type.isInterface = snapshot.isInterface;
    type.isFinal = snapshot.isFinal;
    type.isUninstantiated = snapshot.isUninstantiated;
    type.baseClass = snapshot.baseClass;
    type.baseConstructor = snapshot.baseConstructor;
    type.firstForward = snapshot.firstForward;
    type.implementsIfaces = compilation.copyFrom(
        std::span<const Type* const>(snapshot.implementsIfaces));
    type.declaredIfaces = compilation.copyFrom(
        std::span<const Type* const>(snapshot.declaredIfaces));
    type.baseConstructorCall = snapshot.baseConstructorCall;
    type.cachedBitstreamWidth = snapshot.cachedBitstreamWidth;
    type.cachedHasCycles = snapshot.cachedHasCycles;
    type.specializationDepth = snapshot.specializationDepth;
    type.headerIndex = SymbolIndex(snapshot.headerIndex);
    return {};
}
} // namespace slang::serialization::detail
