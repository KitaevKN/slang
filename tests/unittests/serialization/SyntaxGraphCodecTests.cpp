// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SyntaxGraphCodec.h"
#include "Test.h"

using namespace slang::serialization;
using namespace slang::serialization::detail;
using namespace slang::syntax;

namespace {
std::vector<byte> makeImage(const std::vector<OwnedRecord>& records) {
    std::vector<RecordInput> inputs;
    for (auto& record : records)
        inputs.push_back({record.kind, record.id, record.payload});
    auto image = writeRecordTables(inputs, {});
    if (!image)
        FAIL(image.error());
    return std::move(*image);
}

EncodedSyntaxGraph captureImage(std::string_view text, std::string& expected) {
    SourceManager source;
    auto tree = SyntaxTree::fromText(text, source, "образ.sv");
    REQUIRE(tree->diagnostics().empty());
    expected = tree->root().toString();
    std::array<const SyntaxNode*, 2> roots{&tree->root(), &tree->root()};
    auto graph = captureSyntaxGraph(source, roots, tree->getSourceBufferIds());
    if (!graph)
        FAIL(graph.error());
    auto encoded = encodeSyntaxGraph(*graph);
    if (!encoded)
        FAIL(encoded.error());
    return std::move(*encoded);
}
} // namespace

TEST_CASE("Syntax component image restores after discarding all producer and byte storage",
          "[slcu]") {
    std::string expected;
    auto encoded = captureImage(R"(`define ID(x) x
module m;
    typedef enum { A, B=2 } E;
    localparam logic [129:0] W = `ID(130'sh1xz123456789abcdef);
    localparam string F = `__FILE__;
    localparam int L = `__LINE__;
    // comment
endmodule
)",
                                expected);
    auto bytes = makeImage(encoded.records);
    auto decoded = decodeSyntaxGraph(bytes, encoded.roots);
    if (!decoded)
        FAIL(decoded.error());
    auto reencoded = encodeSyntaxGraph(decoded->graph);
    REQUIRE(reencoded);
    CHECK(makeImage(reencoded->records) == bytes);
    CHECK(reencoded->roots == encoded.roots);
    encoded = {};
    reencoded = EncodedSyntaxGraph{};
    bytes.clear();
    bytes.shrink_to_fit();
    SourceManager receiver;
    auto restored = restoreSyntaxGraph(receiver, decoded->graph);
    REQUIRE(restored);
    decoded = DecodedSyntaxGraph{};
    REQUIRE(restored->roots.size() == 2);
    CHECK(restored->roots[0] == restored->roots[1]);
    CHECK(restored->roots[0]->toString() == expected);
}

TEST_CASE("Syntax image normalizes forward sparse and maximum wire IDs", "[slcu]") {
    std::string expected;
    auto encoded = captureImage("module m; int x; assign x=x+1; endmodule", expected);
    uint64_t originalRoot = encoded.roots[0].value;
    auto renamed = [&](RecordDomain domain, uint64_t id) {
        if (!id)
            return uint64_t(0);
        if (domain == RecordDomain::Syntax && id == originalRoot)
            return UINT64_MAX;
        return id * 17 + uint64_t(domain) * 1000;
    };
    for (auto& record : encoded.records) {
        if (record.kind == RecordKind::SyntaxNode) {
            auto value = decodeSyntax(record.payload);
            REQUIRE(value);
            record.id = renamed(RecordDomain::Syntax, record.id);
            value->parent.value = renamed(RecordDomain::Syntax, value->parent.value);
            for (auto& field : value->fields) {
                for (auto& child : field)
                    child.id = renamed(child.domain, child.id);
            }
            record.payload = encodeSyntax(*value);
        }
        else if (record.kind == RecordKind::Token) {
            auto value = decodeToken(record.payload);
            REQUIRE(value);
            record.id = renamed(RecordDomain::Token, record.id);
            for (auto& trivia : value->trivia)
                trivia.value = renamed(RecordDomain::Trivia, trivia.value);
            record.payload = encodeToken(*value);
        }
        else if (record.kind == RecordKind::Trivia) {
            auto value = decodeTrivia(record.payload);
            REQUIRE(value);
            record.id = renamed(RecordDomain::Trivia, record.id);
            value->syntax.value = renamed(RecordDomain::Syntax, value->syntax.value);
            for (auto& token : value->tokens)
                token.value = renamed(RecordDomain::Token, token.value);
            record.payload = encodeTrivia(*value);
        }
    }
    for (auto& root : encoded.roots)
        root.value = renamed(RecordDomain::Syntax, root.value);
    auto bytes = makeImage(encoded.records);
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto rootRecord = view->find(RecordDomain::Syntax, UINT64_MAX);
    REQUIRE(rootRecord);
    CHECK(view->getRecords()[*rootRecord].kind == uint32_t(RecordKind::SyntaxNode));
    CHECK_FALSE(view->find(RecordDomain::None, 0));
    CHECK_FALSE(view->find(RecordDomain::Token, UINT64_MAX));
    auto decoded = decodeSyntaxGraph(*view, encoded.roots);
    if (!decoded)
        FAIL(decoded.error());
    auto local = decoded->getLocalId(RecordDomain::Syntax, UINT64_MAX);
    REQUIRE(local);
    CHECK(*local == decoded->graph.roots[0].value);
    SourceManager receiver;
    auto restored = restoreSyntaxGraph(receiver, decoded->graph);
    REQUIRE(restored);
    CHECK(restored->roots[0]->toString() == expected);
}

TEST_CASE("Syntax image reader rejects dangling references roots and limits", "[slcu]") {
    std::string expected;
    auto encoded = captureImage("module m; int x; endmodule", expected);
    auto bytes = makeImage(encoded.records);
    std::array<SyntaxId, 1> invalidRoots{{{UINT64_MAX}}};
    CHECK_FALSE(decodeSyntaxGraph(bytes, invalidRoots));
    for (int i = 0; i < 3; i++) {
        SyntaxGraphLimits limits;
        if (i == 0)
            limits.maxBytes = 0;
        if (i == 1)
            limits.maxObjects = 0;
        if (i == 2)
            limits.maxEdges = 0;
        CHECK_FALSE(decodeSyntaxGraph(bytes, encoded.roots, {}, limits));
    }
    bool changed = false;
    for (auto& record : encoded.records) {
        if (record.kind == RecordKind::Token) {
            auto value = decodeToken(record.payload);
            REQUIRE(value);
            if (value->rawText.value) {
                value->rawText = {UINT64_MAX};
                record.payload = encodeToken(*value);
                changed = true;
                break;
            }
        }
    }
    REQUIRE(changed);
    CHECK_FALSE(decodeSyntaxGraph(makeImage(encoded.records), encoded.roots));
    bytes.back() ^= byte{1};
    CHECK_FALSE(RecordTableView::read(bytes));
}
