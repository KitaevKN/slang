// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>

#include "slang/ast/symbols/CompilationUnitSymbols.h"

namespace slang::serialization::detail {

// Native graph edges are remapped before restoration. A null scope denotes the
// destination root without calling Compilation::getRoot (which finalizes).
struct DefinitionRegistrySnapshot {
    struct NameEntry {
        std::string name;
        const ast::Scope* scope;
        std::vector<ast::Symbol*> definitions;
        bool hasNestedDefinition;
    };
    struct SyntaxEntry {
        const syntax::ModuleDeclarationSyntax* syntax;
        const ast::Scope* scope;
        ast::DefinitionSymbol* definition;
    };
    std::vector<const ast::DefinitionSymbol*> ownedDefinitions;
    std::vector<NameEntry> names;
    std::vector<SyntaxEntry> syntax;
};

struct SLANG_EXPORT DefinitionRegistrySnapshotAccess {
    static nonstd::expected<DefinitionRegistrySnapshot, std::string> capture(
        const ast::Compilation& compilation);
    // Restores exact indexes into an empty registry, without replaying duplicate,
    // extern or time-scale diagnostics. Cross-unit merging is a separate operation.
    // Ownership is transferred only after all edges and indexes validate.
    static nonstd::expected<void, std::string> restore(
        ast::Compilation& compilation, const DefinitionRegistrySnapshot& snapshot,
        std::vector<std::unique_ptr<ast::DefinitionSymbol>>& definitions);
};

} // namespace slang::serialization::detail
