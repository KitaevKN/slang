// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>
#include <variant>

#include "slang/ast/symbols/CompilationUnitSymbols.h"

namespace slang::serialization::detail {

struct CompilationUnitSnapshot {
    std::optional<TimeScale> timeScale;
    bool usesTimeScale = false;
    bool anyMembers = false;
    std::optional<SourceRange> unitsRange;
    std::optional<SourceRange> precisionRange;
    const syntax::SyntaxNode* syntax = nullptr;
};

struct ParameterSnapshot {
    struct SyntaxValue {
        const syntax::ParameterDeclarationSyntax* syntax;
        const syntax::DeclaratorSyntax* declaration;
    };
    struct SyntaxType {
        const syntax::TypeParameterDeclarationSyntax* syntax;
        const syntax::TypeAssignmentSyntax* declaration;
    };
    struct GivenValue {
        const ast::Type* type;
        const ast::Expression* initializer;
    };
    struct GivenType {
        const ast::Type* type;
    };
    std::variant<SyntaxValue, SyntaxType, GivenValue, GivenType> value;
    std::string name;
    SourceLocation location;
    std::vector<const syntax::AttributeInstanceSyntax*> attributes;
    bool isLocal = false;
    bool isPort = false;
};

struct DefinitionSnapshot {
    std::string name;
    SourceLocation location;
    const ast::Scope* parent = nullptr;
    uint32_t index = 0;
    const syntax::SyntaxNode* syntax = nullptr;
    const ast::NetType* defaultNetType = nullptr;
    const SourceLibrary* sourceLibrary = nullptr;
    ast::DefinitionKind kind = ast::DefinitionKind::Module;
    ast::VariableLifetime lifetime = ast::VariableLifetime::Static;
    ast::UnconnectedDrive unconnectedDrive = ast::UnconnectedDrive::None;
    bool cellDefine = false;
    std::optional<TimeScale> timeScale;
    std::vector<ParameterSnapshot> parameters;
    const syntax::PortListSyntax* portList = nullptr;
    const syntax::ModuleHeaderSyntax* externHeader = nullptr;
    std::vector<std::string> modports;
    struct Bind {
        // liblist is kept separately as owning snapshot storage.
        ast::BindDirectiveInfo info;
        std::vector<const SourceLibrary*> libraries;
    };
    std::vector<Bind> binds;
    const syntax::SyntaxTree* syntaxTree = nullptr;
    bool hasNonAnsiPorts = false;
};

// Native edges and source locations must be remapped before these factories run.
// Scope and Compilation registration are separate fixup phases.
struct SLANG_EXPORT CompilationUnitSnapshotAccess {
    static nonstd::expected<ast::CompilationUnitSymbol*, std::string> allocate(
        ast::Compilation& compilation, const SourceLibrary& library);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::CompilationUnitSymbol& unit,
                                                       const CompilationUnitSnapshot& snapshot);
    static CompilationUnitSnapshot capture(const ast::CompilationUnitSymbol& unit);
    static nonstd::expected<ast::CompilationUnitSymbol*, std::string> restore(
        ast::Compilation& compilation, const SourceLibrary& library,
        const CompilationUnitSnapshot& snapshot);
};

struct SLANG_EXPORT DefinitionSnapshotAccess {
    static nonstd::expected<DefinitionSnapshot, std::string> capture(
        const ast::DefinitionSymbol& def);
    static nonstd::expected<std::unique_ptr<ast::DefinitionSymbol>, std::string> allocate(
        ast::Compilation& compilation, const ast::NetType& netType, const SourceLibrary& library);
    // Fix fields without publishing parent/index; scope graph publication follows.
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::DefinitionSymbol& definition,
                                                       const DefinitionSnapshot& snapshot);
    // The caller transfers the returned ownership into Compilation's normal
    // definition storage after validating all graph references and indexes.
    static nonstd::expected<std::unique_ptr<ast::DefinitionSymbol>, std::string> restore(
        ast::Compilation& compilation, const DefinitionSnapshot& snapshot);
};

} // namespace slang::serialization::detail
