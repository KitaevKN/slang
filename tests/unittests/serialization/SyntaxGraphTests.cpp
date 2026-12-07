// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SyntaxGraph.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;
using namespace slang::syntax;

namespace {
SyntaxGraph captureText(std::string_view text) {
    SourceManager source;
    auto tree = SyntaxTree::fromText(text, source);
    std::array<const SyntaxNode*, 1> roots{&tree->root()};
    auto result = captureSyntaxGraph(source, roots, tree->getSourceBufferIds());
    if (!result)
        FAIL(result.error());
    return std::move(*result);
}
} // namespace

TEST_CASE("Owning syntax graph restores macros and values after producer destruction", "[slcu]") {
    std::string text = R"(`define CAT(a,b) a``b
`define STR(x) `"x`"
module `CAT(m,0);
localparam string S = `STR(hello);
localparam string F = `__FILE__;
localparam int L = `__LINE__;
localparam logic [129:0] W = 130'sh1xz123456789abcdef;
typedef enum logic [1:0] { A, B=2, C } E;
// retained comment
endmodule
)";
    SyntaxGraph graph;
    std::string expected;
    {
        SourceManager source;
        auto tree = SyntaxTree::fromText(text, source, "граф.sv");
        REQUIRE(tree->diagnostics().empty());
        expected = tree->root().toString();
        std::array<const SyntaxNode*, 2> roots{&tree->root(), &tree->root()};
        auto captured = captureSyntaxGraph(source, roots, tree->getSourceBufferIds());
        if (!captured)
            FAIL(captured.error());
        graph = std::move(*captured);
    }
    REQUIRE(validateSyntaxGraph(graph));
    SourceManager receiver;
    auto restored = restoreSyntaxGraph(receiver, graph);
    if (!restored)
        FAIL(restored.error());
    graph = {};
    REQUIRE(restored->roots.size() == 2);
    CHECK(restored->roots[0] == restored->roots[1]);
    CHECK(restored->roots[0]->toString() == expected);
    CHECK(restored->roots[0]->containsEnum());
    REQUIRE(restored->sources.roots.size() == 1);
    CHECK(receiver.getSourceOriginalText(restored->sources.roots[0]) == text);
    bool foundWideInteger = false;
    for (size_t i = 1; i < restored->tokens.size(); i++) {
        auto token = restored->tokens[i];
        if (token.kind == TokenKind::IntegerLiteral && token.intValue().getBitWidth() == 130) {
            foundWideInteger = true;
            CHECK(exactlyEqual(token.intValue(), SVInt::fromString("130'sh1xz123456789abcdef")));
        }
    }
    CHECK(foundWideInteger);
}

TEST_CASE("Owning syntax graph retains shared token and node identities", "[slcu]") {
    SyntaxGraph graph;
    {
        BumpAllocator alloc;
        SourceManager source;
        Token token(alloc, TokenKind::Identifier, {}, "id", SourceLocation::NoLocation);
        auto left = alloc.emplace<IdentifierNameSyntax>(token);
        auto right = alloc.emplace<IdentifierNameSyntax>(token);
        auto root = alloc.emplace<BinaryExpressionSyntax>(
            SyntaxKind::AddExpression, *left,
            Token::createMissing(alloc, TokenKind::Plus, SourceLocation::NoLocation),
            SyntaxList<AttributeInstanceSyntax>{}, *right);
        std::array<const SyntaxNode*, 1> roots{root};
        auto captured = captureSyntaxGraph(source, roots, {});
        REQUIRE(captured);
        graph = std::move(*captured);
        REQUIRE(graph.tokens.size() == 2);
    }
    SourceManager source;
    auto restored = restoreSyntaxGraph(source, graph);
    REQUIRE(restored);
    auto& expression = restored->roots[0]->as<BinaryExpressionSyntax>();
    CHECK(expression.left->as<IdentifierNameSyntax>().identifier ==
          expression.right->as<IdentifierNameSyntax>().identifier);
    CHECK(expression.operatorToken.isMissing());
    CHECK(expression.left->parent == &expression);
    CHECK(expression.right->parent == &expression);
}

TEST_CASE("Syntax metadata references share capture identities without adding roots", "[slcu]") {
    CapturedSyntaxGraph captured;
    SyntaxId childId, detachedId;
    uint64_t sourceId;
    {
        SourceManager source;
        auto tree = SyntaxTree::fromText("module m; endmodule", source);
        auto detached = SyntaxTree::fromText("module extra; endmodule", source);
        std::array<const SyntaxNode*, 1> roots{&tree->root()};
        auto child = tree->root().childNode(0);
        REQUIRE(child);
        std::array<const SyntaxNode*, 3> extra{child, &detached->root(), child};
        std::array<Token, 3> tokens{tree->root().getFirstToken(), Token{},
                                    tree->root().getFirstToken()};
        auto result = captureSyntaxGraph(source, roots, tree->getSourceBufferIds(), extra, tokens);
        if (!result)
            FAIL(result.error());
        captured = std::move(*result);
        childId = captured.syntaxIds.at(child);
        detachedId = captured.syntaxIds.at(&detached->root());
        sourceId = captured.sourceIds.at(detached->getSourceBufferIds()[0]);
        CHECK(captured.graph.roots.size() == 1);
        CHECK(captured.graph.sources.roots.size() == 1);
        CHECK(captured.extraTokens[0] == captured.extraTokens[2]);
        CHECK(captured.extraTokens[0] != captured.extraTokens[1]);

        SyntaxGraphLimits limits;
        limits.maxEdges = 1;
        CHECK_FALSE(captureSyntaxGraph(source, roots, {}, extra, tokens, limits));
        extra[0] = nullptr;
        CHECK_FALSE(captureSyntaxGraph(source, roots, {}, extra, tokens));
    }
    SourceManager source;
    auto restored = restoreSyntaxGraph(source, captured.graph);
    REQUIRE(restored);
    CHECK(restored->syntax[childId.value]->parent == restored->roots[0]);
    CHECK(restored->syntax[detachedId.value]->toString() == "module extra; endmodule");
    CHECK(source.getSourceOriginalText(restored->sources.buffers[sourceId]) ==
          "module extra; endmodule");
    CHECK(restored->tokens[captured.extraTokens[0].value] == restored->roots[0]->getFirstToken());
    CHECK_FALSE(restored->tokens[captured.extraTokens[1].value]);
}

TEST_CASE("Syntax graph rejects cycles dangling references metadata and limits", "[slcu]") {
    auto graph = captureText("module m; int x; endmodule");
    SourceManager receiver;
    auto reject = [&](const SyntaxGraph& invalid) {
        CHECK_FALSE(validateSyntaxGraph(invalid));
        auto before = receiver.getAllBuffers().size();
        CHECK_FALSE(restoreSyntaxGraph(receiver, invalid));
        CHECK(receiver.getAllBuffers().size() == before);
    };
    auto invalid = graph;
    invalid.syntax[0].parent = {1};
    reject(invalid);
    invalid = graph;
    invalid.tokens[0].rawText = {UINT64_MAX};
    reject(invalid);
    invalid = graph;
    REQUIRE(!invalid.locations.empty());
    invalid.locations[0].offset = UINT64_MAX;
    reject(invalid);
    invalid = graph;
    auto& loc = invalid.locations[0];
    auto file = std::get_if<FileSourceRecord>(&invalid.sources.sources[size_t(loc.source - 1)]);
    REQUIRE(file);
    loc.offset = file->snapshot.originalBytes.size();
    reject(invalid);
    invalid = graph;
    TriviaPayload skipped;
    skipped.kind = *WireEnum<TriviaKind>::encode(TriviaKind::SkippedTokens);
    skipped.tokens = {{1}};
    invalid.trivia.push_back(skipped);
    invalid.tokens[0].trivia.push_back({invalid.trivia.size()});
    reject(invalid);
    for (int limit = 0; limit < 4; limit++) {
        SyntaxGraphLimits limits;
        if (limit == 0)
            limits.maxObjects = 0;
        if (limit == 1)
            limits.maxEdges = 0;
        if (limit == 2)
            limits.maxBytes = 0;
        if (limit == 3)
            limits.maxDepth = 1;
        CHECK_FALSE(validateSyntaxGraph(graph, limits));
        CHECK_FALSE(restoreSyntaxGraph(receiver, graph, {}, limits));
    }
    CHECK(receiver.getAllBuffers().empty());
}

TEST_CASE("Owning syntax graph retains parser recovery data", "[slcu]") {
    for (auto text : {"module m; int x = ; endmodule", "module m; @@@ int x; endmodule"}) {
        SyntaxGraph graph;
        std::string expected;
        {
            SourceManager source;
            auto tree = SyntaxTree::fromText(text, source);
            REQUIRE_FALSE(tree->diagnostics().empty());
            expected = tree->root().toString();
            std::array<const SyntaxNode*, 1> roots{&tree->root()};
            auto captured = captureSyntaxGraph(source, roots, tree->getSourceBufferIds());
            if (!captured)
                FAIL(captured.error());
            graph = std::move(*captured);
        }
        SourceManager receiver;
        auto restored = restoreSyntaxGraph(receiver, graph);
        if (!restored)
            FAIL(restored.error());
        graph = {};
        CHECK(restored->roots[0]->toString() == expected);
    }
}
