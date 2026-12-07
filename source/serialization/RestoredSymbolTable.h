// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "EnumGraph.h"
#include "RecordReader.h"
#include "References.h"

#include "slang/ast/Expression.h"
#include "slang/ast/Patterns.h"
#include "slang/ast/Symbol.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {
struct DefinitionRegistrySnapshot;

// Receiving identities for local symbols, expressions, declared types and enum declarations. Other
// object categories and immutable builtin/provider resolution use their typed readers.
// Compilation owns arena objects. This table retains nontrivial definitions until
// registry adoption; Compilation must outlive the table.
class SLANG_EXPORT RestoredSymbolTable {
public:
    static nonstd::expected<RestoredSymbolTable, std::string> create(
        ast::Compilation& compilation, const RecordTableView& view,
        std::span<const BuiltinReference> builtins = {}, uint64_t maxObjects = 1'000'000,
        uint64_t maxEntries = 8'000'000);

    RestoredSymbolTable(RestoredSymbolTable&&) = default;
    RestoredSymbolTable& operator=(RestoredSymbolTable&&) = delete;
    RestoredSymbolTable(const RestoredSymbolTable&) = delete;
    RestoredSymbolTable& operator=(const RestoredSymbolTable&) = delete;

    nonstd::expected<void, std::string> bind(ObjectId id, ast::Symbol& symbol);
    nonstd::expected<void, std::string> bind(ObjectId id, ast::DeclaredType& type);
    nonstd::expected<void, std::string> bind(ObjectId id, ast::EnumDeclaration& declaration);
    nonstd::expected<void, std::string> bind(ObjectId id, ast::Expression& expression);
    nonstd::expected<void, std::string> bind(ObjectId id, ast::Pattern& pattern);
    nonstd::expected<void, std::string> ownDefinition(
        ObjectId id, std::unique_ptr<ast::DefinitionSymbol> definition);
    // Transfer ownership only after registry validation, in saved registration order.
    nonstd::expected<void, std::string> adoptDefinitions(
        const DefinitionRegistrySnapshot& registry);
    ast::Symbol* getSymbol(ObjectId id) const;
    ast::DeclaredType* getDeclaredType(ObjectId id) const;
    ObjectId getDeclaredTypeId(ObjectId owner) const;
    ast::EnumDeclaration* getEnumDeclaration(ObjectId id) const;
    ast::Expression* getExpression(ObjectId id) const;
    ast::Pattern* getPattern(ObjectId id) const;
    std::span<const EnumDeclarationRecordGroup> getEnumDeclarations() const { return enums; }
    std::optional<size_t> getRecordIndex(ObjectId id) const;
    ast::Compilation& getCompilation() const { return compilation; }
    bool allBound() const { return boundCount == entries.size(); }
    size_t size() const { return entries.size(); }

private:
    explicit RestoredSymbolTable(ast::Compilation& compilation) : compilation(compilation) {}
    struct Entry {
        size_t recordIndex;
        ast::SymbolKind kind = ast::SymbolKind::Unknown;
        ObjectId owner;
        ObjectId declaredTypeId;
        ast::Symbol* symbol = nullptr;
        ast::DeclaredType* declaredType = nullptr;
        ObjectId sharedDeclaration;
        bool isEnumDeclaration = false;
        ast::EnumDeclaration* enumDeclaration = nullptr;
        std::optional<ast::ExpressionKind> expressionKind;
        ast::Expression* expression = nullptr;
        std::optional<ast::PatternKind> patternKind;
        ast::Pattern* pattern = nullptr;
    };
    ast::Compilation& compilation;
    flat_hash_map<uint64_t, Entry> entries;
    flat_hash_map<const ast::Symbol*, uint64_t> symbols;
    std::vector<std::unique_ptr<ast::DefinitionSymbol>> definitions;
    std::vector<EnumDeclarationRecordGroup> enums;
    flat_hash_map<const ast::EnumDeclaration*, uint64_t> enumIdentities;
    flat_hash_map<const ast::Expression*, uint64_t> expressions;
    flat_hash_map<const ast::Pattern*, uint64_t> patterns;
    size_t boundCount = 0;
};

} // namespace slang::serialization::detail
