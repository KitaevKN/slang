// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "RestoredSymbolTable.h"

#include "BinaryIO.h"
#include "DeclaredTypeRecords.h"
#include "DeclaredTypeSnapshot.h"
#include "DefinitionRegistrySnapshot.h"
#include "SlcuRecordKind.h"
#include "SlcuWireEnums.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {

nonstd::expected<RestoredSymbolTable, std::string> RestoredSymbolTable::create(
    ast::Compilation& compilation, const RecordTableView& view,
    std::span<const BuiltinReference> builtins, uint64_t maxObjects, uint64_t maxEntries) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore symbols into a frozen compilation"s);
    RestoredSymbolTable result(compilation);
    auto records = view.getRecords();
    for (size_t i = 0; i < records.size(); i++) {
        auto kind = RecordKind(records[i].kind);
        bool symbol = isSymbolRecordKind(kind);
        bool expression = isExpressionRecordKind(kind);
        bool pattern = isPatternRecordKind(kind);
        if (!symbol && !expression && !pattern && kind != RecordKind::DeclaredType &&
            kind != RecordKind::EnumDeclaration)
            continue;
        if (result.entries.size() >= maxObjects)
            return nonstd::make_unexpected("receiving symbol identity limit exceeded"s);
        Entry entry{};
        entry.recordIndex = i;
        entry.isEnumDeclaration = kind == RecordKind::EnumDeclaration;
        if (symbol || expression || pattern) {
            // Concrete symbols and expressions begin with a length-prefixed common payload.
            BinaryReader reader(view.getPayload(i));
            uint64_t size, code;
            std::span<const byte> common;
            if (!reader.read(size, 8) || !reader.readBytes(size, common))
                return nonstd::make_unexpected("invalid common symbol prefix"s);
            BinaryReader prefix(common);
            if (!prefix.read(code, 4))
                return nonstd::make_unexpected("missing common symbol kind"s);
            if (symbol) {
                auto native = WireEnum<ast::SymbolKind>::decode(uint32_t(code));
                if (!native || *native == ast::SymbolKind::Unknown)
                    return nonstd::make_unexpected("unknown receiving symbol kind"s);
                entry.kind = *native;
            }
            else if (expression) {
                entry.expressionKind = WireEnum<ast::ExpressionKind>::decode(uint32_t(code));
                if (!entry.expressionKind)
                    return nonstd::make_unexpected("unknown receiving expression kind"s);
            }
            else {
                entry.patternKind = WireEnum<ast::PatternKind>::decode(uint32_t(code));
                if (!entry.patternKind)
                    return nonstd::make_unexpected("unknown receiving pattern kind"s);
            }
        }
        result.entries.emplace(records[i].id, entry);
    }
    auto owners = indexDeclaredTypeOwners(view, builtins, maxObjects, maxEntries, &result.enums);
    if (!owners)
        return nonstd::make_unexpected(owners.error());
    for (auto& owner : *owners) {
        auto& entry = result.entries.at(owner.declaredType.value);
        entry.owner = owner.owner;
        entry.sharedDeclaration = owner.enumDeclaration;
        if (!owner.enumDeclaration.value)
            result.entries.at(owner.owner.value).declaredTypeId = owner.declaredType;
    }
    for (auto& [id, entry] : result.entries) {
        if (entry.kind == ast::SymbolKind::Unknown && !entry.isEnumDeclaration &&
            !entry.expressionKind && !entry.patternKind && !entry.owner.value)
            return nonstd::make_unexpected("declared type has no supported receiving owner"s);
    }
    return result;
}

nonstd::expected<void, std::string> RestoredSymbolTable::ownDefinition(
    ObjectId id, std::unique_ptr<ast::DefinitionSymbol> definition) {
    if (!definition || getSymbol(id))
        return nonstd::make_unexpected("invalid owned definition identity"s);
    auto result = bind(id, *definition);
    if (!result)
        return nonstd::make_unexpected(result.error());
    definitions.push_back(std::move(definition));
    return {};
}

nonstd::expected<void, std::string> RestoredSymbolTable::adoptDefinitions(
    const DefinitionRegistrySnapshot& registry) {
    if (!allBound() || registry.ownedDefinitions.size() != definitions.size())
        return nonstd::make_unexpected("definition adoption identity count mismatch"s);
    flat_hash_map<const ast::DefinitionSymbol*, size_t> indices;
    for (size_t i = 0; i < definitions.size(); i++)
        indices.emplace(definitions[i].get(), i);
    std::vector<size_t> order;
    for (auto definition : registry.ownedDefinitions) {
        auto it = indices.find(definition);
        if (it == indices.end())
            return nonstd::make_unexpected("unowned or duplicate definition adoption edge"s);
        order.push_back(it->second);
        indices.erase(it);
    }
    std::vector<std::unique_ptr<ast::DefinitionSymbol>> ordered;
    ordered.reserve(order.size());
    for (auto index : order)
        ordered.push_back(std::move(definitions[index]));
    auto result = DefinitionRegistrySnapshotAccess::restore(compilation, registry, ordered);
    if (!result) {
        for (size_t i = 0; i < order.size(); i++)
            definitions[order[i]] = std::move(ordered[i]);
        return nonstd::make_unexpected(result.error());
    }
    definitions.clear();
    return {};
}

nonstd::expected<void, std::string> RestoredSymbolTable::bind(ObjectId id, ast::Symbol& symbol) {
    auto it = entries.find(id.value);
    if (compilation.isFrozen() || it == entries.end() || it->second.kind != symbol.kind ||
        it->second.kind == ast::SymbolKind::Unknown)
        return nonstd::make_unexpected("receiving symbol kind or identity mismatch"s);
    if (auto scope = symbol.as_if<ast::Scope>(); scope && &scope->getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign receiving symbol scope"s);
    if (auto parent = symbol.getParentScope(); parent && &parent->getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign receiving symbol parent"s);
    if (it->second.symbol)
        return it->second.symbol == &symbol
                   ? nonstd::expected<void, std::string>{}
                   : nonstd::make_unexpected("receiving symbol identity already bound"s);
    if (symbols.contains(&symbol))
        return nonstd::make_unexpected("receiving symbol aliases multiple local identities"s);
    symbols.emplace(&symbol, id.value);
    it->second.symbol = &symbol;
    boundCount++;
    return {};
}

nonstd::expected<void, std::string> RestoredSymbolTable::bind(ObjectId id,
                                                              ast::DeclaredType& type) {
    auto it = entries.find(id.value);
    if (compilation.isFrozen() || it == entries.end() ||
        it->second.kind != ast::SymbolKind::Unknown || it->second.isEnumDeclaration ||
        it->second.expressionKind || it->second.patternKind ||
        (it->second.declaredType && it->second.declaredType != &type))
        return nonstd::make_unexpected("receiving declared type identity mismatch"s);
    auto owner = getSymbol(it->second.owner);
    if (!owner)
        return nonstd::make_unexpected("receiving declared type has no owner"s);
    if (it->second.sharedDeclaration.value) {
        auto snapshot = DeclaredTypeSnapshotAccess::capture(type);
        if (!snapshot || snapshot->parent != owner || owner->getDeclaredType() == &type ||
            !snapshot->flags.has(ast::DeclaredTypeFlags::EnumValues))
            return nonstd::make_unexpected("receiving shared enum type has a different owner"s);
    }
    else if (owner->getDeclaredType() != &type)
        return nonstd::make_unexpected("receiving declared type is not embedded in its owner"s);
    if (!it->second.declaredType) {
        it->second.declaredType = &type;
        boundCount++;
    }
    return {};
}

nonstd::expected<void, std::string> RestoredSymbolTable::bind(ObjectId id,
                                                              ast::EnumDeclaration& declaration) {
    auto it = entries.find(id.value);
    if (compilation.isFrozen() || it == entries.end() || !it->second.isEnumDeclaration ||
        &declaration.scope.getCompilation() != &compilation)
        return nonstd::make_unexpected("receiving enum declaration identity mismatch"s);
    if (it->second.enumDeclaration)
        return it->second.enumDeclaration == &declaration
                   ? nonstd::expected<void, std::string>{}
                   : nonstd::make_unexpected("enum declaration identity is already bound"s);
    if (!enumIdentities.emplace(&declaration, id.value).second)
        return nonstd::make_unexpected("enum declaration has multiple identities"s);
    it->second.enumDeclaration = &declaration;
    boundCount++;
    return {};
}

ast::EnumDeclaration* RestoredSymbolTable::getEnumDeclaration(ObjectId id) const {
    auto it = entries.find(id.value);
    return it == entries.end() ? nullptr : it->second.enumDeclaration;
}

nonstd::expected<void, std::string> RestoredSymbolTable::bind(ObjectId id,
                                                              ast::Expression& expression) {
    auto it = entries.find(id.value);
    if (compilation.isFrozen() || it == entries.end() ||
        it->second.expressionKind != expression.kind || !expression.type)
        return nonstd::make_unexpected("receiving expression kind or identity mismatch"s);
    if (auto scope = expression.type->getParentScope();
        scope && &scope->getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign receiving expression type"s);
    if (it->second.expression)
        return it->second.expression == &expression
                   ? nonstd::expected<void, std::string>{}
                   : nonstd::make_unexpected("receiving expression identity already bound"s);
    if (!expressions.emplace(&expression, id.value).second)
        return nonstd::make_unexpected("receiving expression aliases multiple local identities"s);
    it->second.expression = &expression;
    boundCount++;
    return {};
}

nonstd::expected<void, std::string> RestoredSymbolTable::bind(ObjectId id, ast::Pattern& pattern) {
    auto it = entries.find(id.value);
    if (compilation.isFrozen() || it == entries.end() || it->second.patternKind != pattern.kind)
        return nonstd::make_unexpected("receiving pattern kind or identity mismatch"s);
    if (it->second.pattern)
        return it->second.pattern == &pattern
                   ? nonstd::expected<void, std::string>{}
                   : nonstd::make_unexpected("receiving pattern identity already bound"s);
    if (!patterns.emplace(&pattern, id.value).second)
        return nonstd::make_unexpected("receiving pattern aliases multiple local identities"s);
    it->second.pattern = &pattern;
    boundCount++;
    return {};
}

ast::Pattern* RestoredSymbolTable::getPattern(ObjectId id) const {
    auto it = entries.find(id.value);
    return it == entries.end() ? nullptr : it->second.pattern;
}

ast::Expression* RestoredSymbolTable::getExpression(ObjectId id) const {
    auto it = entries.find(id.value);
    return it == entries.end() ? nullptr : it->second.expression;
}

ast::Symbol* RestoredSymbolTable::getSymbol(ObjectId id) const {
    auto it = entries.find(id.value);
    return it == entries.end() ? nullptr : it->second.symbol;
}
ast::DeclaredType* RestoredSymbolTable::getDeclaredType(ObjectId id) const {
    auto it = entries.find(id.value);
    return it == entries.end() ? nullptr : it->second.declaredType;
}
ObjectId RestoredSymbolTable::getDeclaredTypeId(ObjectId owner) const {
    auto it = entries.find(owner.value);
    return it == entries.end() ? ObjectId{} : it->second.declaredTypeId;
}
std::optional<size_t> RestoredSymbolTable::getRecordIndex(ObjectId id) const {
    auto it = entries.find(id.value);
    return it == entries.end() ? std::nullopt : std::optional(it->second.recordIndex);
}

} // namespace slang::serialization::detail
