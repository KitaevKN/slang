// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/MetadataRecords.h"
#include "../../../source/serialization/PreprocessorMetadataCodec.h"
#include "../../../source/serialization/SyntaxGraph.h"
#include "../../../source/serialization/SyntaxTreeSnapshot.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;
using namespace slang::syntax;

TEST_CASE("Preprocessor metadata retains includes and historical macro definitions", "[slcu]") {
    SyntaxGraph graph;
    PreprocessorMetadataPayload payload;
    std::vector<std::string> paths, definitions;
    {
        SourceManager source;
        REQUIRE_FALSE(source.addUserDirectories(findTestDir()));
        auto tree = SyntaxTree::fromText(R"(
`define X 123
module m;
localparam int I = `X;
localparam string S =
`include "local.svh"
;
localparam string T =
`include "local.svh"
;
endmodule
`undef X
`define X 456
`include "__slcu_missing_header__.svh"
)",
                                         source);
        auto& metadata = tree->getPreprocessorMetadata();
        REQUIRE(metadata.includeDirectives.size() == 3);
        REQUIRE(metadata.macroRefs.size() == 2);
        REQUIRE(metadata.includeDirectives[0].buffer);
        REQUIRE_FALSE(metadata.includeDirectives[2].buffer);
        std::vector<const SyntaxNode*> extra;
        extra.insert(extra.end(), metadata.definedMacros.begin(), metadata.definedMacros.end());
        for (auto& include : metadata.includeDirectives) {
            extra.push_back(include.syntax);
            paths.emplace_back(include.path);
        }
        for (auto& ref : metadata.macroRefs) {
            extra.push_back(ref.syntax);
            extra.push_back(ref.definition);
            definitions.push_back(ref.definition->toString());
        }
        std::array<const SyntaxNode*, 1> roots{&tree->root()};
        auto captured = captureSyntaxGraph(source, roots, tree->getSourceBufferIds(), extra, {});
        REQUIRE(captured);
        auto saved = capturePreprocessorMetadata(
            metadata,
            [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
                return captured->syntaxIds.at(&node);
            },
            [&](BufferID id) -> nonstd::expected<SourceId, std::string> {
                return SourceId{captured->sourceIds.at(id)};
            });
        REQUIRE(saved);
        std::vector<std::string> strings;
        auto bytes = encodePreprocessorMetadata(
            *saved, [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
                strings.emplace_back(text);
                return StringId{strings.size()};
            });
        REQUIRE(bytes);
        auto decoded = decodePreprocessorMetadata(
            *bytes, [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
                return strings.at(size_t(id.value - 1));
            });
        REQUIRE(decoded);
        payload = std::move(*decoded);
        graph = std::move(captured->graph);
    }
    SourceManager source;
    auto native = restoreSyntaxGraph(source, graph);
    REQUIRE(native);
    auto resolveSyntax = [&](SyntaxId id) -> SyntaxNode* {
        return id.value < native->syntax.size() ? native->syntax[size_t(id.value)] : nullptr;
    };
    auto resolveSource = [&](SourceId id) -> std::optional<SourceBuffer> {
        if (!id.value || id.value >= native->sources.buffers.size() ||
            !std::holds_alternative<FileSourceRecord>(graph.sources.sources[size_t(id.value - 1)]))
            return std::nullopt;
        auto buffer = native->sources.buffers[size_t(id.value)];
        return SourceBuffer{source.getSourceText(buffer), source.getLibraryFor(buffer), buffer};
    };
    auto restored = restorePreprocessorMetadata(*native->alloc, payload, resolveSyntax,
                                                resolveSource);
    REQUIRE(restored);
    REQUIRE(restored->includeDirectives.size() == paths.size());
    for (size_t i = 0; i < paths.size(); i++)
        CHECK(restored->includeDirectives[i].path == paths[i]);
    REQUIRE(restored->macroRefs.size() == definitions.size());
    for (size_t i = 0; i < definitions.size(); i++)
        CHECK(restored->macroRefs[i].definition->toString() == definitions[i]);
    CHECK(restored->macroRefs[0].definition == restored->macroRefs[1].definition);
    CHECK(restored->macroRefs[0].syntax->kind == SyntaxKind::MacroUsage);
    CHECK(restored->macroRefs[1].syntax->kind == SyntaxKind::UndefDirective);
    CHECK(restored->includeDirectives[0].buffer.id != restored->includeDirectives[1].buffer.id);
    CHECK(restored->includeDirectives[0].buffer.data == restored->includeDirectives[1].buffer.data);
    CHECK_FALSE(restored->includeDirectives[2].buffer);
    CHECK(restored->sourceBufferIds == native->sources.roots);

    CHECK_FALSE(
        restorePreprocessorMetadata(*native->alloc, payload, resolveSyntax, resolveSource, 0));
    CHECK_FALSE(restorePreprocessorMetadata(*native->alloc, payload, resolveSyntax, resolveSource,
                                            1'000'000, 0));
    auto bad = payload;
    bad.macroRefs[0].definition = bad.macroRefs[0].syntax;
    CHECK_FALSE(restorePreprocessorMetadata(*native->alloc, bad, resolveSyntax, resolveSource));
    bad = payload;
    bad.includeDirectives[0].buffer = SourceId{UINT64_MAX};
    CHECK_FALSE(restorePreprocessorMetadata(*native->alloc, bad, resolveSyntax, resolveSource));
    bad = payload;
    bad.sourceBufferIds[0] = {};
    CHECK_FALSE(restorePreprocessorMetadata(*native->alloc, bad, resolveSyntax, resolveSource));
    bad = payload;
    bad.definedMacros.push_back(bad.includeDirectives[0].syntax);
    CHECK_FALSE(restorePreprocessorMetadata(*native->alloc, bad, resolveSyntax, resolveSource));
    payload = {};
    graph = {};
    CHECK(restored->includeDirectives[0].path == "local.svh");
    CHECK(restored->macroRefs[0].definition->toString() == definitions[0]);
    std::shared_ptr<BumpAllocator> arena(std::move(native->alloc));
    auto tree = SyntaxTreeSnapshotAccess::restore(native->roots[0], nullptr, source, arena, {}, {},
                                                  std::move(*restored), {}, false);
    REQUIRE(tree);
    native = RestoredSyntaxGraph{};
    arena.reset();
    CHECK((*tree)->getIncludeDirectives()[0].path == "local.svh");
    CHECK((*tree)->getMacroRefs()[0].definition->toString() == definitions[0]);
}
