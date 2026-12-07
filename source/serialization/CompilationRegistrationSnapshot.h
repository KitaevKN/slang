// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "CompilationDiagnosticState.h"
#include "CompilationEnumState.h"
#include "CompilationSyntaxSnapshot.h"
#include "CompilationTypeState.h"
#include "CompilationVectorState.h"
#include "ScopeSnapshot.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/syntax/SyntaxTree.h"

namespace slang::serialization::detail {

struct CompilationRegistrationSnapshot {
    struct Metadata {
        const syntax::ModuleDeclarationSyntax* syntax;
        const syntax::SyntaxTree* tree;
        const ast::NetType* defaultNetType;
        std::optional<TimeScale> timeScale;
        ast::UnconnectedDrive unconnectedDrive;
        bool cellDefine;
    };
    ScopeSnapshot root;
    std::vector<const ast::CompilationUnitSymbol*> units;
    std::vector<std::shared_ptr<syntax::SyntaxTree>> trees;
    // User package lookup bindings; the receiving builtin std binding is retained.
    std::vector<const ast::PackageSymbol*> packages;
    std::vector<Metadata> metadata;
    std::vector<const SourceLibrary*> libraries;
    std::vector<std::string> globalInstantiations;
    bool anyElemsWithTimescales = false;
};

// Native registration state, not the complete Compilation checkpoint. All native
// edges must already refer to the destination graph, including metadata net types.
struct SLANG_EXPORT CompilationRegistrationSnapshotAccess {
    static nonstd::expected<CompilationVectorSnapshot, std::string> captureVectors(
        const ast::Compilation& compilation, uint64_t maxEntries = 1'000'000);
    static nonstd::expected<void, std::string> restoreVectors(
        ast::Compilation& compilation, const CompilationVectorSnapshot& snapshot);
    static nonstd::expected<CompilationTypeState, std::string> captureTypeState(
        const ast::Compilation& compilation);
    static nonstd::expected<void, std::string> restoreTypeState(ast::Compilation& compilation,
                                                                const CompilationTypeState& value);
    static nonstd::expected<CompilationEnumSnapshot, std::string> captureEnums(
        const ast::Compilation& compilation, uint64_t maxEntries = 1'000'000,
        uint64_t maxEdges = 8'000'000, uint64_t maxDepth = 1024);
    static nonstd::expected<void, std::string> restoreEnums(
        ast::Compilation& compilation, const CompilationEnumSnapshot& snapshot);
    // Access the receiving root without triggering Compilation::getRoot finalization.
    static const ast::RootSymbol& getRoot(const ast::Compilation& compilation);
    static nonstd::expected<CompilationDiagnosticSnapshot, std::string> captureDiagnostics(
        const ast::Compilation& compilation);
    static nonstd::expected<void, std::string> restoreDiagnostics(
        ast::Compilation& compilation, const CompilationDiagnosticSnapshot& snapshot);
    static nonstd::expected<CompilationSyntaxSnapshot, std::string> captureSyntaxState(
        const ast::Compilation& compilation);
    // Publish already resolved syntax indexes without replaying declaration checks.
    static nonstd::expected<void, std::string> restoreSyntaxState(
        ast::Compilation& compilation, const CompilationSyntaxSnapshot& snapshot);
    // Retain validated source graph library metadata before restoring buffers and
    // symbols. Reuse compatible destination identities without publishing lookup
    // bindings; registration publishes those separately. On failure retain nothing.
    static nonstd::expected<std::vector<const SourceLibrary*>, std::string> restoreLibraries(
        ast::Compilation& compilation, std::span<const SourceLibrary> libraries);
    static nonstd::expected<CompilationRegistrationSnapshot, std::string> capture(
        const ast::Compilation& compilation);
    static nonstd::expected<void, std::string> restore(
        ast::Compilation& compilation, const CompilationRegistrationSnapshot& snapshot);
};

} // namespace slang::serialization::detail
