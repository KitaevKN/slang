// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "StatementBlockSnapshot.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<StatementBlockSnapshot, std::string> StatementBlockSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::StatementBlockSymbol& block,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    if (&block.getCompilation() != &compilation || block.name.size() > maxNameBytes ||
        block.blocks.size() > maxEntries ||
        compilation.getAttributes(block).size() > maxEntries - block.blocks.size())
        return nonstd::make_unexpected("invalid statement block capture state or limit"s);
    return StatementBlockSnapshot{SymbolSnapshotAccess::capture(compilation, block),
                                  block.blockKind,
                                  block.defaultLifetime,
                                  {block.blocks.begin(), block.blocks.end()},
                                  block.stmt};
}

nonstd::expected<ast::StatementBlockSymbol*, std::string> StatementBlockSnapshotAccess::restore(
    ast::Compilation& compilation, const StatementBlockSnapshot& snapshot, uint64_t maxEntries,
    uint64_t maxNameBytes) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore a block into a frozen compilation"s);
    auto block = compilation.emplace<ast::StatementBlockSymbol>(compilation, "",
                                                                snapshot.common.location,
                                                                ast::StatementBlockKind::Sequential,
                                                                ast::VariableLifetime::Static);
    auto status = restore(compilation, *block, snapshot, maxEntries, maxNameBytes);
    if (!status)
        return nonstd::make_unexpected(status.error());
    return block;
}

nonstd::expected<void, std::string> StatementBlockSnapshotAccess::restore(
    ast::Compilation& compilation, ast::StatementBlockSymbol& block,
    const StatementBlockSnapshot& snapshot, uint64_t maxEntries, uint64_t maxNameBytes) {
    using namespace ast;
    using namespace syntax;
    if (compilation.isFrozen() || &block.getCompilation() != &compilation ||
        snapshot.common.kind != SymbolKind::StatementBlock ||
        snapshot.common.name.size() > maxNameBytes || snapshot.blocks.size() > maxEntries ||
        snapshot.common.attributes.size() > maxEntries - snapshot.blocks.size() ||
        block.getFirstMember() || !block.blocks.empty() || block.stmt ||
        (snapshot.defaultLifetime != VariableLifetime::Automatic &&
         snapshot.defaultLifetime != VariableLifetime::Static))
        return nonstd::make_unexpected("invalid statement block restore state or target"s);
    switch (snapshot.blockKind) {
        case StatementBlockKind::Sequential:
        case StatementBlockKind::JoinAll:
        case StatementBlockKind::JoinAny:
        case StatementBlockKind::JoinNone:
            break;
        default:
            return nonstd::make_unexpected("invalid statement block kind"s);
    }
    if (auto node = snapshot.common.syntax;
        node && !StatementSyntax::isKind(node->kind) &&
        node->kind != SyntaxKind::ConditionalPattern && node->kind != SyntaxKind::PatternCaseItem &&
        node->kind != SyntaxKind::RsRule && node->kind != SyntaxKind::RsCodeBlock)
        return nonstd::make_unexpected("invalid statement block syntax"s);
    for (auto nested : snapshot.blocks)
        if (!nested || nested == &block || &nested->getCompilation() != &compilation)
            return nonstd::make_unexpected("invalid nested statement block reference"s);
    auto common = SymbolSnapshotAccess::restore(compilation, block, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    block.blockKind = snapshot.blockKind;
    block.defaultLifetime = snapshot.defaultLifetime;
    block.blocks = compilation.copyFrom(
        std::span<const StatementBlockSymbol* const>(snapshot.blocks));
    block.stmt = snapshot.statement;
    return {};
}

} // namespace slang::serialization::detail
