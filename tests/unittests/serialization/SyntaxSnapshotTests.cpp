// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SyntaxSnapshot.h"
#include "../../../source/serialization/SyntaxValueCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"
#include "slang/util/BumpAllocator.h"

using namespace slang::serialization::detail;
using namespace slang::syntax;

namespace {
SyntaxNode* restoreTree(const SyntaxNode& source, BumpAllocator& alloc,
                        flat_hash_map<const SyntaxNode*, SyntaxNode*>& identities) {
    auto found = identities.find(&source);
    if (found != identities.end())
        return found->second;
    auto snapshot = captureSyntax(source);
    REQUIRE(snapshot);
    CHECK(snapshot->parent == static_cast<const SyntaxNode*>(source.parent));
    std::vector<const SyntaxNode*> nodes;
    std::vector<Token> tokens;
    auto encoded = encodeSyntaxValue(
        *snapshot,
        [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
            nodes.push_back(&node);
            return SyntaxId{nodes.size()};
        },
        [&](Token token) -> nonstd::expected<TokenId, std::string> {
            tokens.push_back(token);
            return TokenId{tokens.size()};
        });
    REQUIRE(encoded);
    auto decoded = decodeSyntax(encodeSyntax(*encoded));
    REQUIRE(decoded);
    auto result = restoreSyntaxValue(
        alloc, *decoded,
        [&](SyntaxId id) -> nonstd::expected<SyntaxNode*, std::string> {
            if (!id.value || id.value > nodes.size())
                return nonstd::make_unexpected("missing node"s);
            return restoreTree(*nodes[size_t(id.value - 1)], alloc, identities);
        },
        [&](TokenId id) -> nonstd::expected<Token, std::string> {
            if (!id.value || id.value > tokens.size())
                return nonstd::make_unexpected("missing token"s);
            return tokens[size_t(id.value - 1)];
        });
    REQUIRE(result);
    identities.emplace(&source, *result);
    return *result;
}
} // namespace

TEST_CASE("Generated syntax restoration preserves declared fields and parent links", "[slcu]") {
    auto tree = SyntaxTree::fromText(R"(
package p;
    typedef enum logic [1:0] { A, B=2, C } e;
    class K #(type T=int);
        T value;
        function automatic T get(input int i=0); return value + T'(i); endfunction
    endclass
endpackage
interface bus(input logic clk);
    logic ready;
    modport master(input clk, output ready);
endinterface
(* keep = 1 *) module m #(parameter int N=2)(input logic clk, output logic [N-1:0] q);
    import p::*;
    wire [3:0] x = {2{2'b01}};
    always_ff @(posedge clk) begin : block1
        for (int i=0; i<N; i++) q[i] <= x[i] ? 1'b0 : 1'b1;
    end
    assert property (@(posedge clk) q[0] |=> ##1 q[1]);
endmodule : m
)");
    REQUIRE(tree->diagnostics().empty());
    BumpAllocator alloc;
    flat_hash_map<const SyntaxNode*, SyntaxNode*> identities;
    auto root = restoreTree(tree->root(), alloc, identities);
    CHECK(root != &tree->root());
    CHECK(root->toString() == tree->root().toString());
    CHECK(root->parent == nullptr);
    CHECK(root->containsEnum());
    for (auto [oldNode, newNode] : identities) {
        auto expected = captureSyntax(*oldNode);
        auto actual = captureSyntax(*newNode);
        REQUIRE(expected);
        REQUIRE(actual);
        CHECK(expected->kind == actual->kind);
        CHECK(expected->containsEnum == actual->containsEnum);
        if (expected->parent)
            CHECK(actual->parent == identities.at(expected->parent));
        REQUIRE(expected->fields.size() == actual->fields.size());
        for (size_t i = 0; i < expected->fields.size(); i++) {
            auto& a = expected->fields[i];
            auto& b = actual->fields[i];
            CHECK(a.name == b.name);
            REQUIRE(a.children.size() == b.children.size());
            for (size_t j = 0; j < a.children.size(); j++) {
                REQUIRE(a.children[j].isNode() == b.children[j].isNode());
                if (a.children[j].isNode())
                    CHECK(b.children[j].node() == identities.at(a.children[j].node()));
                else
                    CHECK(a.children[j].token().toString() == b.children[j].token().toString());
            }
        }
    }
}

TEST_CASE("Syntax restore rejects wrong fields before changing parent or allocating", "[slcu]") {
    BumpAllocator alloc;
    auto token = Token::createMissing(alloc, TokenKind::Identifier, {});
    auto leaf = alloc.emplace<IdentifierNameSyntax>(token);
    auto before = alloc.getTotalBytesAllocated();
    std::vector<std::vector<TokenOrSyntax>> fields;
    CHECK_FALSE(restoreSyntax(alloc, SyntaxKind::IdentifierName, false, fields));
    fields = {{leaf}};
    CHECK_FALSE(restoreSyntax(alloc, SyntaxKind::IdentifierName, false, fields));
    fields = {{token}, {token}};
    CHECK_FALSE(restoreSyntax(alloc, SyntaxKind::IdentifierName, false, fields));
    // Binary expression fields: left, operator, attributes list, right.
    fields = {{leaf}, {token}, {}, {TokenOrSyntax(static_cast<SyntaxNode*>(nullptr))}};
    CHECK_FALSE(restoreSyntax(alloc, SyntaxKind::AddExpression, false, fields));
    CHECK(leaf->parent == nullptr);
    CHECK(alloc.getTotalBytesAllocated() == before);
    CHECK_FALSE(restoreSyntax(alloc, SyntaxKind::Unknown, false, {}));
}

TEST_CASE("Generated syntax restore preserves recovery and directive nodes", "[slcu]") {
    for (auto text : {"module m; wire x = ; endmodule", "module m(input logic a,); endmodule",
                      "`timescale 1ns / 1ps\nmodule m; endmodule"}) {
        auto tree = SyntaxTree::fromText(text);
        BumpAllocator alloc;
        flat_hash_map<const SyntaxNode*, SyntaxNode*> identities;
        auto root = restoreTree(tree->root(), alloc, identities);
        CHECK(root->toString() == tree->root().toString());
        // Directive syntax lives on trivia edges, separate from ordinary fields.
        for (auto trivia : tree->root().getFirstToken().trivia()) {
            if (auto directive = trivia.syntax()) {
                auto clone = restoreTree(*directive, alloc, identities);
                CHECK(clone->toString() == directive->toString());
            }
        }
    }
}

TEST_CASE("Syntax record restoration rejects missing and wrong concrete references", "[slcu]") {
    auto tree = SyntaxTree::fromText("module m; endmodule");
    auto module = &tree->root();
    BumpAllocator alloc;
    auto leaf = alloc.emplace<IdentifierNameSyntax>(
        Token::createMissing(alloc, TokenKind::Identifier, {}));
    auto snapshot = captureSyntax(*leaf);
    REQUIRE(snapshot);
    auto noNode = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
        return SyntaxId{1};
    };
    auto noToken = [](Token) -> nonstd::expected<TokenId, std::string> { return TokenId{0}; };
    CHECK_FALSE(encodeSyntaxValue(*snapshot, noNode, noToken));
    snapshot->fields[0].name = "wrong";
    CHECK_FALSE(encodeSyntaxValue(*snapshot, noNode, noToken));
    SyntaxPayload value;
    value.kind = *WireEnum<SyntaxKind>::encode(SyntaxKind::AddExpression);
    value.fields = {
        {{RecordDomain::Syntax, 1}}, {{RecordDomain::Token, 2}}, {}, {{RecordDomain::Syntax, 3}}};
    auto token = [](TokenId) -> nonstd::expected<Token, std::string> { return Token{}; };
    auto before = alloc.allocate(0, 1);
    auto wrong = [&](SyntaxId) -> nonstd::expected<SyntaxNode*, std::string> { return module; };
    CHECK_FALSE(restoreSyntaxValue(alloc, value, wrong, token));
    auto missing = [](SyntaxId) -> nonstd::expected<SyntaxNode*, std::string> {
        return nonstd::make_unexpected("missing node"s);
    };
    CHECK_FALSE(restoreSyntaxValue(alloc, value, missing, token));
    CHECK(alloc.allocate(0, 1) == before);
    CHECK(leaf->parent == nullptr);
}
