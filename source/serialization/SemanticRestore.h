// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once
#include "DeclaredTypeCodec.h"
#include "RestoredSymbolTable.h"
#include "SymbolCodec.h"
#include "SyntaxGraph.h"
namespace slang::serialization::detail {
struct SemanticRestoreContext {
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> string;
    function_ref<nonstd::expected<SourceLocation, std::string>(LocationId)> location;
    function_ref<const syntax::SyntaxNode*(SyntaxId)> syntax;
    function_ref<const ast::Symbol*(const Reference&)> nonlocalSymbol;
    function_ref<const ast::DeclaredType*(const Reference&)> nonlocalDeclaredType;
    function_ref<const ast::Expression*(const Reference&)> expression;
    function_ref<const ast::Statement*(const Reference&)> statement;
    function_ref<const ast::TimingControl*(const Reference&)> timing;
    function_ref<const VariableDimensions*(const Reference&)> dimensions;
    function_ref<const SourceLibrary*(const Reference&)> library;
    function_ref<const ConstantValue*(ValueId)> value;
    function_ref<const syntax::SyntaxTree*(const Reference&)> tree;
    std::span<const BuiltinReference> builtins;
    function_ref<const ast::EnumDeclaration*(const Reference&)> nonlocalEnumDeclaration = nullptr;
};
// Staged local graph operations. Allocate every supported symbol before fixup;
// embedded DeclaredTypes are registered alongside their owners. No scope or root
// registration is published here. On any failure discard the receiving attempt.
// Unsupported concrete records are errors, never omitted or semantically rebuilt.
SLANG_EXPORT nonstd::expected<void, std::string> allocateSemanticSymbol(
    ast::Compilation& compilation, const RecordTableView& view, RestoredSymbolTable& objects,
    ObjectId id, const SemanticRestoreContext& context, const SyntaxGraphLimits& limits = {});
// Allocate constructor prerequisites first, independently of record order.
// This requires a fresh table; individual allocation remains available to callers
// that have already established the prerequisite order.
SLANG_EXPORT nonstd::expected<void, std::string> allocateSemanticSymbols(
    ast::Compilation& compilation, const RecordTableView& view, RestoredSymbolTable& objects,
    const SemanticRestoreContext& context, const SyntaxGraphLimits& limits = {});
SLANG_EXPORT nonstd::expected<void, std::string> restoreSemanticSymbol(
    ast::Compilation& compilation, const RecordTableView& view, RestoredSymbolTable& objects,
    ObjectId id, const SemanticRestoreContext& context, const SyntaxGraphLimits& limits = {});
SLANG_EXPORT nonstd::expected<void, std::string> restoreSemanticDeclaredType(
    const RecordTableView& view, RestoredSymbolTable& objects, ObjectId id,
    const SemanticRestoreContext& context);
// Fill declaration value spans after symbol and declared type fields, before
// publishing the separate compilation enum registry.
SLANG_EXPORT nonstd::expected<void, std::string> restoreSemanticEnums(
    ast::Compilation& compilation, const RecordTableView& view, RestoredSymbolTable& objects,
    const SemanticRestoreContext& context, const SyntaxGraphLimits& limits = {});
// Publish local scope member lists and caches after object field fixups. Nonlocal
// ScopeState owners require Compilation/provider registration and are rejected here.
SLANG_EXPORT nonstd::expected<void, std::string> restoreSemanticScopes(
    ast::Compilation& compilation, const RecordTableView& view, RestoredSymbolTable& objects,
    const SemanticRestoreContext& context, const SyntaxGraphLimits& limits = {});
// Apply parent/index attachments after local members and root registration. Hidden
// nonmembers receive their saved parent without being inserted into member/name lists.
SLANG_EXPORT nonstd::expected<void, std::string> restoreSemanticParents(
    ast::Compilation& compilation, const RecordTableView& view, RestoredSymbolTable& objects,
    const SemanticRestoreContext& context, const SyntaxGraphLimits& limits = {});
// Restore saved ValueSymbol -> PortSymbol lists after parent publication. Port
// type resolution is not replayed to reconstruct these reverse edges.
SLANG_EXPORT nonstd::expected<void, std::string> restoreSemanticPortBackrefs(
    ast::Compilation& compilation, const RecordTableView& view, RestoredSymbolTable& objects,
    const SemanticRestoreContext& context, const SyntaxGraphLimits& limits = {});
} // namespace slang::serialization::detail
