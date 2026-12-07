// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationUnitSnapshot.h"

#include "TimeScaleIO.h"
#include <algorithm>

#include "slang/ast/types/NetType.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
std::string_view copyString(ast::Compilation& compilation, std::string_view value) {
    auto copy = compilation.copyFrom(std::span<const char>(value.data(), value.size()));
    return {copy.data(), copy.size()};
}
} // namespace

CompilationUnitSnapshot CompilationUnitSnapshotAccess::capture(
    const ast::CompilationUnitSymbol& unit) {
    return {unit.timeScale,  unit.usesTimeScale,  unit.anyMembers,
            unit.unitsRange, unit.precisionRange, unit.getSyntax()};
}

nonstd::expected<ast::CompilationUnitSymbol*, std::string> CompilationUnitSnapshotAccess::allocate(
    ast::Compilation& compilation, const SourceLibrary& library) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot allocate a unit in a frozen compilation"s);
    using Unit = ast::CompilationUnitSymbol;
    static_assert(std::is_trivially_destructible_v<Unit>);
    return new (compilation.allocate(sizeof(Unit), alignof(Unit)))
        Unit(compilation, library, Unit::RestoreTag{});
}

nonstd::expected<ast::CompilationUnitSymbol*, std::string> CompilationUnitSnapshotAccess::restore(
    ast::Compilation& compilation, const SourceLibrary& library,
    const CompilationUnitSnapshot& snapshot) {
    auto unit = allocate(compilation, library);
    if (!unit)
        return nonstd::make_unexpected(unit.error());
    auto status = restore(compilation, **unit, snapshot);
    if (!status)
        return nonstd::make_unexpected(status.error());
    return *unit;
}

nonstd::expected<void, std::string> CompilationUnitSnapshotAccess::restore(
    ast::Compilation& compilation, ast::CompilationUnitSymbol& unit,
    const CompilationUnitSnapshot& snapshot) {
    if (compilation.isFrozen() || &unit.getCompilation() != &compilation ||
        !validTimeScale(snapshot.timeScale) || unit.getParentScope() || unit.getFirstMember() ||
        unit.timeScale || unit.usesTimeScale || unit.anyMembers || unit.unitsRange ||
        unit.precisionRange || unit.getSyntax() || !compilation.getAttributes(unit).empty())
        return nonstd::make_unexpected("invalid compilation unit restore state or target"s);
    unit.timeScale = snapshot.timeScale;
    unit.usesTimeScale = snapshot.usesTimeScale;
    unit.anyMembers = snapshot.anyMembers;
    unit.unitsRange = snapshot.unitsRange;
    unit.precisionRange = snapshot.precisionRange;
    if (snapshot.syntax)
        unit.setSyntax(*snapshot.syntax);
    return {};
}

nonstd::expected<DefinitionSnapshot, std::string> DefinitionSnapshotAccess::capture(
    const ast::DefinitionSymbol& def) {
    if (def.getInstanceCount())
        return nonstd::make_unexpected("instantiated definition is outside RegisteredUnit"s);
    DefinitionSnapshot result;
    result.name = def.name;
    result.location = def.location;
    result.parent = def.getParentScope();
    result.index = uint32_t(def.getIndex());
    result.syntax = def.getSyntax();
    result.defaultNetType = &def.defaultNetType;
    result.sourceLibrary = &def.sourceLibrary;
    result.kind = def.definitionKind;
    result.lifetime = def.defaultLifetime;
    result.unconnectedDrive = def.unconnectedDrive;
    result.cellDefine = def.cellDefine;
    result.timeScale = def.timeScale;
    for (auto& param : def.parameters) {
        ParameterSnapshot saved;
        saved.name = param.name;
        saved.location = param.location;
        saved.attributes.assign(param.attributes.begin(), param.attributes.end());
        saved.isLocal = param.isLocalParam;
        saved.isPort = param.isPortParam;
        if (param.hasSyntax) {
            if (param.isTypeParam)
                saved.value = ParameterSnapshot::SyntaxType{param.typeSyntax, param.typeDecl};
            else
                saved.value = ParameterSnapshot::SyntaxValue{param.valueSyntax, param.valueDecl};
        }
        else if (param.isTypeParam)
            saved.value = ParameterSnapshot::GivenType{param.givenType};
        else
            saved.value = ParameterSnapshot::GivenValue{param.givenType, param.givenInitializer};
        result.parameters.push_back(std::move(saved));
    }
    result.portList = def.portList;
    result.externHeader = def.externHeader;
    for (auto name : def.modports)
        result.modports.emplace_back(name);
    std::ranges::sort(result.modports);
    for (auto& bind : def.bindDirectives) {
        DefinitionSnapshot::Bind saved{bind, {bind.liblist.begin(), bind.liblist.end()}};
        saved.info.liblist = {};
        result.binds.push_back(std::move(saved));
    }
    result.syntaxTree = def.syntaxTree;
    result.hasNonAnsiPorts = def.hasNonAnsiPorts;
    return result;
}

nonstd::expected<void, std::string> DefinitionSnapshotAccess::restore(
    ast::Compilation& compilation, ast::DefinitionSymbol& definition,
    const DefinitionSnapshot& snapshot) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (compilation.isFrozen() || !snapshot.parent ||
        &snapshot.parent->getCompilation() != &compilation || !snapshot.defaultNetType ||
        !snapshot.sourceLibrary || !validTimeScale(snapshot.timeScale))
        return fail("invalid definition restore context");
    if ((snapshot.kind != ast::DefinitionKind::Module &&
         snapshot.kind != ast::DefinitionKind::Interface &&
         snapshot.kind != ast::DefinitionKind::Program) ||
        (snapshot.lifetime != ast::VariableLifetime::Static &&
         snapshot.lifetime != ast::VariableLifetime::Automatic) ||
        (snapshot.unconnectedDrive != ast::UnconnectedDrive::None &&
         snapshot.unconnectedDrive != ast::UnconnectedDrive::Pull0 &&
         snapshot.unconnectedDrive != ast::UnconnectedDrive::Pull1))
        return fail("invalid definition state enum");
    if (!std::ranges::is_sorted(snapshot.modports) ||
        std::adjacent_find(snapshot.modports.begin(), snapshot.modports.end()) !=
            snapshot.modports.end())
        return fail("invalid definition modport names");
    for (auto& parameter : snapshot.parameters) {
        bool valid = std::visit(
            [&](auto& value) {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, ParameterSnapshot::SyntaxValue> ||
                              std::is_same_v<T, ParameterSnapshot::SyntaxType>)
                    return value.syntax && value.declaration;
                else if constexpr (std::is_same_v<T, ParameterSnapshot::GivenValue>)
                    return value.type &&
                           (value.initializer || (parameter.isPort && !parameter.isLocal));
                else
                    return value.type || (parameter.isPort && !parameter.isLocal);
            },
            parameter.value);
        if (!valid)
            return fail("invalid saved parameter declaration");
        for (auto attr : parameter.attributes)
            if (!attr)
                return fail("null parameter attribute");
    }
    for (auto& bind : snapshot.binds) {
        if (!bind.info.bindSyntax || !bind.info.liblist.empty())
            return fail("invalid saved bind metadata");
        for (auto library : bind.libraries)
            if (!library)
                return fail("null bind source library");
    }
    if (&definition.defaultNetType != snapshot.defaultNetType ||
        &definition.sourceLibrary != snapshot.sourceLibrary || definition.getParentScope() ||
        definition.getNextSibling() || definition.getSyntax() || !definition.name.empty() ||
        definition.getInstanceCount() || !definition.parameters.empty() ||
        !definition.modports.empty() || !definition.bindDirectives.empty() || definition.portList ||
        definition.externHeader || definition.syntaxTree || definition.timeScale ||
        definition.cellDefine || definition.hasNonAnsiPorts ||
        !compilation.getAttributes(definition).empty())
        return fail("occupied or incompatible definition restore target");
    if (auto parent = snapshot.defaultNetType->getParentScope();
        parent && &parent->getCompilation() != &compilation)
        return fail("foreign definition default net type");
    using Definition = ast::DefinitionSymbol;
    auto result = &definition;
    result->name = copyString(compilation, snapshot.name);
    result->location = snapshot.location;
    if (snapshot.syntax)
        result->setSyntax(*snapshot.syntax);
    result->definitionKind = snapshot.kind;
    result->defaultLifetime = snapshot.lifetime;
    result->unconnectedDrive = snapshot.unconnectedDrive;
    result->cellDefine = snapshot.cellDefine;
    result->timeScale = snapshot.timeScale;
    for (auto& parameter : snapshot.parameters) {
        Definition::ParameterDecl restored(Definition::RestoreTag{});
        restored.name = copyString(compilation, parameter.name);
        restored.location = parameter.location;
        restored.attributes = compilation.copyFrom(
            std::span<const syntax::AttributeInstanceSyntax* const>(parameter.attributes));
        restored.isLocalParam = parameter.isLocal;
        restored.isPortParam = parameter.isPort;
        std::visit(
            [&](auto& value) {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, ParameterSnapshot::SyntaxValue>) {
                    restored.hasSyntax = true;
                    restored.valueSyntax = value.syntax;
                    restored.valueDecl = value.declaration;
                }
                else if constexpr (std::is_same_v<T, ParameterSnapshot::SyntaxType>) {
                    restored.hasSyntax = true;
                    restored.isTypeParam = true;
                    restored.typeSyntax = value.syntax;
                    restored.typeDecl = value.declaration;
                }
                else if constexpr (std::is_same_v<T, ParameterSnapshot::GivenValue>) {
                    restored.givenType = value.type;
                    restored.givenInitializer = value.initializer;
                }
                else {
                    restored.isTypeParam = true;
                    restored.givenType = value.type;
                }
            },
            parameter.value);
        result->parameters.push_back(restored);
    }
    result->portList = snapshot.portList;
    result->externHeader = snapshot.externHeader;
    for (auto& name : snapshot.modports)
        result->modports.emplace(copyString(compilation, name));
    for (auto& bind : snapshot.binds) {
        auto restored = bind.info;
        restored.liblist = compilation.copyFrom(
            std::span<const SourceLibrary* const>(bind.libraries));
        result->bindDirectives.push_back(restored);
    }
    result->syntaxTree = snapshot.syntaxTree;
    result->hasNonAnsiPorts = snapshot.hasNonAnsiPorts;
    return {};
}

nonstd::expected<std::unique_ptr<ast::DefinitionSymbol>, std::string> DefinitionSnapshotAccess::
    allocate(ast::Compilation& compilation, const ast::NetType& netType,
             const SourceLibrary& library) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot allocate definition in frozen compilation"s);
    if (auto parent = netType.getParentScope(); parent && &parent->getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign definition default net type"s);
    using Definition = ast::DefinitionSymbol;
    return std::unique_ptr<Definition>(
        new Definition("", SourceLocation{}, netType, library, Definition::RestoreTag{}));
}

nonstd::expected<std::unique_ptr<ast::DefinitionSymbol>, std::string> DefinitionSnapshotAccess::
    restore(ast::Compilation& compilation, const DefinitionSnapshot& snapshot) {
    if (!snapshot.defaultNetType || !snapshot.sourceLibrary)
        return nonstd::make_unexpected("missing definition allocation context"s);
    auto result = allocate(compilation, *snapshot.defaultNetType, *snapshot.sourceLibrary);
    if (!result)
        return nonstd::make_unexpected(result.error());
    auto status = restore(compilation, **result, snapshot);
    if (!status)
        return nonstd::make_unexpected(status.error());
    (*result)->setParent(*snapshot.parent, ast::SymbolIndex(snapshot.index));
    return std::move(*result);
}

} // namespace slang::serialization::detail
