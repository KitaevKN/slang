// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SourceGraph.h"
#include "Test.h"
#include <array>

using namespace slang::serialization::detail;

namespace {
CapturedSourceGraph makeGraph() {
    SourceLibrary library("cells", 3);
    library.includeDirs.emplace_back("virtual/include");
    SourceManager source;
    auto parent = source.assignText("parent.sv", "0123456789\n", {}, &library);
    auto header = source.assignText("header.svh", "abcdef\n", SourceLocation(parent.id, 3),
                                    &library);
    source.assignText("unrelated.sv", "not part of this unit");
    auto macro = source.createExpansionLoc(
        SourceLocation(header.id, 1), {SourceLocation(parent.id, 4), SourceLocation(parent.id, 7)},
        "MACRO"sv);
    auto argument = source.createExpansionLoc(SourceLocation(parent.id, 8), {macro, macro + 2},
                                              true);
    std::array roots{argument.buffer(), header.id, argument.buffer()};
    auto captured = captureSourceGraph(source, roots);
    REQUIRE(captured);
    return std::move(*captured);
}
} // namespace

TEST_CASE("Source graph captures provenance closure and restores local identities", "[slcu]") {
    auto captured = makeGraph();
    auto& graph = captured.graph;
    REQUIRE(graph.sources.size() == 4);
    REQUIRE(graph.roots == std::vector<uint64_t>{4, 2, 4});
    REQUIRE(graph.libraries.size() == 1);
    CHECK(graph.libraries[0].name == "cells");
    CHECK(graph.libraries[0].priority == 3);
    CHECK(graph.libraries[0].includeDirs == std::vector<fs::path>{"virtual/include"});
    CHECK(std::get<FileSourceRecord>(graph.sources[1]).includedFrom.source == 1);
    CHECK(std::get<MacroSourceRecord>(graph.sources[2]).original.source == 2);
    CHECK(std::get<MacroSourceRecord>(graph.sources[3]).expansionStart.source == 3);
    CHECK(captured.sourceIds.size() == 4);

    SourceManager destination;
    auto raw = destination.assignText("header.svh", "different raw version");
    SourceLibrary canonical("cells", 0);
    std::array libraries{&canonical};
    auto restored = restoreSourceGraph(destination, graph, libraries);
    REQUIRE(restored);
    CHECK(restored->roots[0] == restored->buffers[4]);
    CHECK(restored->roots[2] == restored->roots[0]);
    CHECK(destination.getSourceOriginalText(raw.id) == "different raw version");
    CHECK(destination.getSourceOriginalText(restored->buffers[2]) == "abcdef\n");
    CHECK(destination.getLibraryFor(restored->buffers[2]) == &canonical);
    auto argument = restored->getLocation({4, 0});
    REQUIRE(argument);
    CHECK(destination.isMacroArgLoc(*argument));
    CHECK(destination.getMacroName(*argument) == "MACRO"sv);
    CHECK(destination.getFullyOriginalLoc(*argument) == SourceLocation(restored->buffers[1], 8));
    CHECK(destination.getFullyExpandedLoc(*argument) == SourceLocation(restored->buffers[1], 4));
    CHECK(destination.getIncludedFrom(restored->buffers[2]) ==
          SourceLocation(restored->buffers[1], 3));
    auto noLocation = captured.getLocation(SourceLocation::NoLocation);
    REQUIRE(noLocation);
    CHECK(restored->getLocation(*noLocation) == SourceLocation::NoLocation);
    CHECK(restored->getLocation({}) == SourceLocation{});
    CHECK_FALSE(restored->getLocation({0, 1}));
    CHECK_FALSE(restored->getLocation({1, 100}));
    CHECK_FALSE(restored->getLocation({5, 0}));
    CHECK_FALSE(restored->getLocation({UINT64_MAX, 1}));
    CHECK_FALSE(restored->getLocation({3, SourceLocation::NoLocation.offset()}));
    CHECK_FALSE(captured.getLocation(SourceLocation(BufferID(99, "absent"), 0)));
    CHECK_FALSE(captured.getLocation(SourceLocation({}, 1)));
    std::get<FileSourceRecord>(graph.sources[1]).snapshot.originalBytes = "uvwxyz\n";
    auto second = restoreSourceGraph(destination, graph, libraries);
    REQUIRE(second);
    CHECK(second->buffers[2] != restored->buffers[2]);
    CHECK(destination.getSourceOriginalText(second->buffers[2]) == "uvwxyz\n");
    CHECK(destination.getSourceOriginalText(restored->buffers[2]) == "abcdef\n");
    CHECK(destination.getIncludedFrom(second->buffers[2]).buffer() == second->buffers[1]);
    graph = {};
    CHECK(destination.getMacroName(*argument) == "MACRO"sv);
    CHECK(destination.getSourceOriginalText(restored->buffers[2]) == "abcdef\n");
}

TEST_CASE("Source graph rejects invalid state before publishing any buffers", "[slcu]") {
    auto valid = makeGraph().graph;
    SourceManager destination;
    auto original = destination.assignText("existing.sv", "existing");
    auto count = destination.getAllBuffers().size();
    SourceLibrary library("cells", 0);
    std::array libraries{&library};
    auto reject = [&](const SourceGraph& graph, const SourceGraphLimits& limits = {}) {
        CHECK_FALSE(restoreSourceGraph(destination, graph, libraries, limits));
        CHECK(destination.getAllBuffers().size() == count);
        CHECK(destination.getSourceOriginalText(original.id) == "existing");
    };
    auto bad = valid;
    std::get<MacroSourceRecord>(bad.sources[3]).original.source = 4;
    reject(bad);
    bad = valid;
    std::get<MacroSourceRecord>(bad.sources[2]).expansionEnd.source = 5;
    reject(bad);
    bad = valid;
    std::get<FileSourceRecord>(bad.sources[0]).includedFrom = {0, 1};
    reject(bad);
    bad = valid;
    std::get<FileSourceRecord>(bad.sources[1]).includedFrom.offset = 100;
    reject(bad);
    bad = valid;
    std::get<FileSourceRecord>(bad.sources[1]).library = 2;
    reject(bad);
    bad = valid;
    bad.roots[0] = 0;
    reject(bad);
    bad = valid;
    auto& snapshot = std::get<FileSourceRecord>(bad.sources[1]).snapshot;
    snapshot.originalBytes.clear();
    snapshot.appendSentinel = false;
    reject(bad);
    bad = valid;
    std::get<FileSourceRecord>(bad.sources[1]).snapshot.kind = SourceManager::BufferKind::Macro;
    reject(bad);
    bad = valid;
    bad.libraries.push_back(bad.libraries[0]);
    reject(bad);
    bad = valid;
    bad.libraries[0].name = "other";
    reject(bad);
    SourceGraphLimits limits;
    limits.maxBytes = 1;
    reject(valid, limits);
    limits = {};
    limits.maxSources = 3;
    reject(valid, limits);
    limits = {};
    limits.maxDepth = 3;
    reject(valid, limits);
    CHECK_FALSE(restoreSourceGraph(destination, valid));
    CHECK(destination.getAllBuffers().size() == count);
}

TEST_CASE("Preprocessed source graph restores without parsing on the receiving side", "[slcu]") {
    SourceManager source;
    auto tree = syntax::SyntaxTree::fromText(R"(
`define INNER(x) ((x) + 1)
`define OUTER(x) `INNER(x)
module m;
    int a = `OUTER(2);
    string filename = `__FILE__;
    int line = `__LINE__;
endmodule
)",
                                             source, "macro_graph.sv");
    REQUIRE(tree->diagnostics().empty());
    auto roots = source.getAllBuffers();
    auto captured = captureSourceGraph(source, roots);
    REQUIRE(captured);
    CHECK(captured->graph.sources.size() == roots.size());
    SourceManager destination;
    destination.assignText("first.sv", "first");
    auto restored = restoreSourceGraph(destination, captured->graph);
    REQUIRE(restored);
    for (auto buffer : roots) {
        auto before = SourceLocation(buffer, 0);
        auto reference = captured->getLocation(before);
        REQUIRE(reference);
        auto after = restored->getLocation(*reference);
        REQUIRE(after);
        CHECK(destination.getBufferKind(after->buffer()) == source.getBufferKind(buffer));
        CHECK(destination.getMacroName(*after) == source.getMacroName(before));
        auto spelling = captured->getLocation(source.getFullyOriginalLoc(before));
        auto expanded = captured->getLocation(source.getFullyExpandedLoc(before));
        REQUIRE(spelling);
        REQUIRE(expanded);
        CHECK(destination.getFullyOriginalLoc(*after) == restored->getLocation(*spelling));
        CHECK(destination.getFullyExpandedLoc(*after) == restored->getLocation(*expanded));
    }
}

TEST_CASE("Source graph capture rejects cycles and bounds traversal", "[slcu]") {
    SourceManager source;
    auto file = source.assignText("abc");
    auto next = BufferID(uint32_t(source.getAllBuffers().size() + 1), "cycle"sv);
    auto cycle = source.createExpansionLoc(SourceLocation(next, 0),
                                           {SourceLocation(file.id, 0), SourceLocation(file.id, 1)},
                                           "cycle"sv);
    std::array roots{cycle.buffer()};
    CHECK_FALSE(captureSourceGraph(source, roots));
    roots[0] = {};
    CHECK_FALSE(captureSourceGraph(source, roots));
    roots[0] = file.id;
    SourceGraphLimits limits;
    limits.maxDepth = 0;
    CHECK_FALSE(captureSourceGraph(source, roots, limits));
    limits = {};
    limits.maxBytes = 1;
    CHECK_FALSE(captureSourceGraph(source, roots, limits));
    auto empty = captureSourceGraph(source, {});
    REQUIRE(empty);
    CHECK(empty->graph.sources.empty());
    SourceManager destination;
    REQUIRE(restoreSourceGraph(destination, empty->graph));
    CHECK(destination.getAllBuffers().empty());
}
