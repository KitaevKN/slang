// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ScopeSnapshot.h"

namespace slang::serialization::detail {

// Early lookup and usage state whose values are syntax identities, not new AST
// declarations. Capturing these tables must not invoke lookup or lazy builders.
struct CompilationSyntaxSnapshot {
    struct ExternDefinition {
        std::string name;
        const ast::Scope* scope;
        const syntax::SyntaxNode* syntax;
    };
    struct OutOfBlockDeclaration {
        std::string className;
        std::string declName;
        const ast::Scope* scope;
        const syntax::SyntaxNode* syntax;
        const syntax::ScopedNameSyntax* name;
        ast::SymbolIndex index;
        bool used;
    };
    struct ReferenceUsage {
        const syntax::SyntaxNode* syntax;
        bool read;
        bool written;
    };
    std::vector<ExternDefinition> externDefinitions;
    std::vector<OutOfBlockDeclaration> outOfBlockDeclarations;
    std::vector<ReferenceUsage> referenceUsage;
};

} // namespace slang::serialization::detail
