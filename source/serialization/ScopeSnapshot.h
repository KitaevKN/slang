// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>

#include "slang/ast/Scope.h"

namespace slang::serialization::detail {

// Native checkpoint adapter. Pointers are graph edges, never wire payloads.
struct ScopeSnapshot {
    struct Member {
        const ast::Symbol* symbol;
        uint32_t index;
    };
    using Names = std::vector<std::pair<std::string, const ast::Symbol*>>;
    struct Imports {
        std::vector<const ast::WildcardImportSymbol*> directives;
        Names importedSymbols;
        bool hasForceElaborated = false;
    };
    std::vector<Member> members;
    Names names;
    std::optional<Imports> imports;
    bool needsElaboration = false;
    bool needsPrepass = false;
    bool isUncacheable = false;
    bool hasModportExports = false;
};

// Logical map entries shared by scope and package export snapshots. Native hash
// bucket layout is never persisted; restored key storage belongs to Compilation.
SLANG_EXPORT ScopeSnapshot::Names captureSymbolNames(const ast::SymbolMap& map);
SLANG_EXPORT bool validateSymbolNames(const ScopeSnapshot::Names& names);
SLANG_EXPORT void restoreSymbolNames(ast::Compilation& compilation,
                                     const ScopeSnapshot::Names& names, ast::SymbolMap& map);

struct SLANG_EXPORT ScopeSnapshotAccess {
    // Recover a mutable scope only from an already mutable receiving symbol.
    static ast::Scope* getScope(ast::Symbol& symbol);
    static ScopeSnapshot capture(const ast::Scope& scope);
    // References must already designate destination objects. Only empty scopes
    // and unattached members can be initialized; validation precedes publication.
    static nonstd::expected<void, std::string> restore(ast::Scope& scope,
                                                       const ScopeSnapshot& snapshot);
};

struct SymbolScopeSnapshot {
    const ast::Scope* parent = nullptr;
    uint32_t index = 0;
};

struct SymbolScopeRestore {
    ast::Symbol* symbol;
    SymbolScopeSnapshot state;
};

SLANG_EXPORT SymbolScopeSnapshot captureSymbolScope(const ast::Symbol& symbol);

// Apply after member lists. Existing attachments must match exactly; unattached
// symbols receive their saved parent/index without joining the parent's members.
// Validate the whole batch and its proposed scope ancestry before any mutation.
// maxEntries bounds fixups plus distinct scope ancestors visited by this pass.
SLANG_EXPORT nonstd::expected<void, std::string> restoreSymbolScopes(
    ast::Compilation& compilation, std::span<const SymbolScopeRestore> fixups,
    uint64_t maxEntries = 1'000'000, uint64_t maxDepth = 1024);

} // namespace slang::serialization::detail
