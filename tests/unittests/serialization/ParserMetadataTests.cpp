// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/MetadataRecords.h"
#include "../../../source/serialization/ParserMetadataCodec.h"
#include "../../../source/serialization/SyntaxGraph.h"
#include "../../../source/serialization/SyntaxTreeSnapshot.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;
using namespace slang::syntax;

TEST_CASE("Parser metadata restores saved state and dependency identities", "[slcu]") {
    SyntaxGraph graph;
    ParserMetadataPayload payload;
    std::vector<std::string> declared, referenced;
    {
        SourceManager source;
        auto tree = SyntaxTree::fromText(R"(
`timescale 10ns/1ps
`default_nettype tri
`unconnected_drive pull1
`celldefine
module m;
  import pkg::*;
  typedef enum { A, B } E;
  class C; endclass
  dep d();
  defparam d.P = 1;
  bind d other o();
endmodule
`endcelldefine
`resetall
module n; endmodule
)",
                                         source);
        REQUIRE(tree->diagnostics().empty());
        auto& metadata = tree->getMetadata();
        REQUIRE(metadata.hasDefparams);
        REQUIRE(metadata.hasBindDirectives);
        REQUIRE(metadata.nodeMeta.size() == 2);
        REQUIRE(metadata.enumTypes.size() == 1);
        REQUIRE(metadata.decls.size() == 1);
        for (auto name : metadata.getDeclaredSymbols(true))
            declared.emplace_back(name);
        for (auto name : metadata.getReferencedSymbols())
            referenced.emplace_back(name);
        std::vector<const SyntaxNode*> extra;
        for (auto& [node, state] : metadata.nodeMeta)
            extra.push_back(node);
        extra.insert(extra.end(), metadata.decls.begin(), metadata.decls.end());
        extra.insert(extra.end(), metadata.refs.begin(), metadata.refs.end());
        extra.insert(extra.end(), metadata.enumTypes.begin(), metadata.enumTypes.end());
        std::array<const SyntaxNode*, 1> roots{&tree->root()};
        std::array<Token, 1> tokens{metadata.eofToken};
        auto captured = captureSyntaxGraph(source, roots, tree->getSourceBufferIds(), extra,
                                           tokens);
        REQUIRE(captured);
        auto saved = captureParserMetadata(
            metadata,
            [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
                return captured->syntaxIds.at(&node);
            },
            [&](Token token) -> nonstd::expected<TokenId, std::string> {
                CHECK(token == metadata.eofToken);
                return captured->extraTokens[0];
            });
        REQUIRE(saved);
        auto bytes = encodeParserMetadata(*saved);
        REQUIRE(bytes);
        auto decoded = decodeParserMetadata(*bytes);
        REQUIRE(decoded);
        payload = std::move(*decoded);
        graph = std::move(captured->graph);
    }
    SourceManager source;
    auto native = restoreSyntaxGraph(source, graph);
    REQUIRE(native);
    graph = {};
    auto resolveSyntax = [&](SyntaxId id) -> SyntaxNode* {
        return id.value < native->syntax.size() ? native->syntax[size_t(id.value)] : nullptr;
    };
    auto resolveToken = [&](TokenId id) -> std::optional<Token> {
        if (!id.value || id.value >= native->tokens.size())
            return std::nullopt;
        return native->tokens[size_t(id.value)];
    };
    auto metadata = restoreParserMetadata(payload, resolveSyntax, resolveToken);
    REQUIRE(metadata);
    CHECK(metadata->hasDefparams);
    CHECK(metadata->hasBindDirectives);
    auto names = metadata->getDeclaredSymbols(true);
    REQUIRE(names.size() == declared.size());
    for (size_t i = 0; i < names.size(); i++)
        CHECK(names[i] == declared[i]);
    names = metadata->getReferencedSymbols();
    REQUIRE(names.size() == referenced.size());
    for (size_t i = 0; i < names.size(); i++)
        CHECK(names[i] == referenced[i]);
    auto& state = metadata->nodeMeta[0].second;
    CHECK(state.defaultNetType == TokenKind::TriKeyword);
    CHECK(state.unconnectedDrive == TokenKind::Pull1Keyword);
    CHECK(state.cellDefine);
    CHECK(state.timeScale == TimeScale::fromString("10ns/1ps"));
    CHECK_FALSE(metadata->nodeMeta[1].second.cellDefine);
    CHECK_FALSE(metadata->nodeMeta[1].second.timeScale);
    CHECK(metadata->enumTypes[0] == resolveSyntax(payload.enumTypes[0]));
    CHECK(metadata->eofToken == native->tokens[payload.eofToken.value]);

    CHECK_FALSE(restoreParserMetadata(payload, resolveSyntax, resolveToken, 0));
    auto bad = payload;
    bad.decls[0] = bad.nodeMeta[0].syntax;
    CHECK_FALSE(restoreParserMetadata(bad, resolveSyntax, resolveToken));
    bad = payload;
    bad.refs.push_back(SyntaxId{UINT64_MAX});
    CHECK_FALSE(restoreParserMetadata(bad, resolveSyntax, resolveToken));
    bad = payload;
    bad.enumTypes[0] = bad.nodeMeta[0].syntax;
    CHECK_FALSE(restoreParserMetadata(bad, resolveSyntax, resolveToken));
    bad = payload;
    bad.nodeMeta[0].syntax = payload.decls[0];
    CHECK_FALSE(restoreParserMetadata(bad, resolveSyntax, resolveToken));
    bad = payload;
    bad.nodeMeta[0].defaultNetType = 0;
    CHECK_FALSE(restoreParserMetadata(bad, resolveSyntax, resolveToken));
    bad = payload;
    bad.nodeMeta[0].timeScale->base.magnitude = TimeScaleMagnitude(3);
    CHECK_FALSE(restoreParserMetadata(bad, resolveSyntax, resolveToken));
    bad = payload;
    bad.eofToken = {};
    CHECK_FALSE(restoreParserMetadata(bad, resolveSyntax, resolveToken));

    std::shared_ptr<BumpAllocator> arena(std::move(native->alloc));
    auto tree = SyntaxTreeSnapshotAccess::restore(native->roots[0], nullptr, source, arena, {},
                                                  std::move(*metadata), {}, {}, false);
    REQUIRE(tree);
    native = RestoredSyntaxGraph{};
    arena.reset();
    payload = {};
    CHECK((*tree)->getMetadata().hasDefparams);
    CHECK((*tree)->getMetadata().hasBindDirectives);
    CHECK((*tree)->root().containsEnum());
    names = (*tree)->getMetadata().getDeclaredSymbols(true);
    REQUIRE(names.size() == declared.size());
    for (size_t i = 0; i < names.size(); i++)
        CHECK(names[i] == declared[i]);
}
