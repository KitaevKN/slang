// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SourceGraphCodec.h"
#include "Test.h"

using namespace slang::serialization;
using namespace slang::serialization::detail;

namespace {
EncodedSourceGraph sourceFixture() {
    SourceLibrary library("cells", 2);
    library.includeDirs.emplace_back("missing/include");
    SourceManager source;
    source.setDisableProximatePaths(true);
    std::string text("a\r\nb\0", 5);
    auto first = source.assignText("missing/first.sv", text, {}, &library);
    SmallVector<char> storage;
    storage.append_range(text);
    storage.push_back('\0');
    auto second = source.assignBuffer("missing/second.svh", std::move(storage),
                                      SourceLocation(first.id, 0), &library);
    source.addLineDirective(SourceLocation(first.id, 0), 40, "mapped.sv", 1);
    source.addDiagnosticDirective(SourceLocation(first.id, 3), "width-expand",
                                  DiagnosticSeverity::Ignored);
    auto macro = source.createExpansionLoc(
        SourceLocation(second.id, 0), {SourceLocation(first.id, 0), SourceLocation(first.id, 1)},
        "MACRO"sv);
    std::array roots{macro.buffer(), first.id, second.id, macro.buffer()};
    auto captured = captureSourceGraph(source, roots);
    REQUIRE(captured);
    std::array extra{SourceReference{2, 3}, SourceReference{UINT64_MAX, 0}, SourceReference{},
                     SourceReference{2, 3}, SourceReference{3, 0}};
    auto encoded = encodeSourceGraph(captured->graph, extra);
    REQUIRE(encoded);
    return std::move(*encoded);
}
std::vector<byte> image(const EncodedSourceGraph& encoded) {
    std::vector<RecordInput> records;
    for (auto& record : encoded.records)
        records.push_back({record.kind, record.id, record.payload});
    auto bytes = writeRecordTables(records, {});
    REQUIRE(bytes);
    return std::move(*bytes);
}
OwnedRecord& record(EncodedSourceGraph& encoded, RecordKind kind) {
    auto it = std::ranges::find(encoded.records, kind, &OwnedRecord::kind);
    REQUIRE(it != encoded.records.end());
    return *it;
}
} // namespace

TEST_CASE("Binary source graph restores owning snapshots and shared blobs", "[slcu]") {
    auto encoded = sourceFixture();
    CHECK(std::ranges::count(encoded.records, RecordKind::SourceBlob, &OwnedRecord::kind) == 1);
    CHECK(encoded.locations[0] == encoded.locations[3]);
    CHECK(encoded.locations[2].value == 0);
    auto bytes = image(encoded);
    CHECK(bytes == image(sourceFixture()));
    auto decoded = decodeSourceGraph(bytes);
    REQUIRE(decoded);
    REQUIRE(decoded->graph.sources.size() == 3);
    REQUIRE(decoded->graph.libraries.size() == 1);
    CHECK(decoded->graph.libraries[0].priority == 2);
    CHECK(decoded->graph.libraries[0].includeDirs[0] == "missing/include");
    auto reference = decoded->getLocation(encoded.locations[0]);
    REQUIRE(reference);
    auto noLocation = decoded->getLocation(encoded.locations[1]);
    REQUIRE(noLocation);
    CHECK_FALSE(decoded->getLocation({999}));
    bytes.clear();
    bytes.shrink_to_fit();
    encoded = {};
    SourceManager destination;
    destination.assignText("unrelated", "unrelated");
    SourceLibrary canonical = decoded->graph.libraries[0];
    std::array libraries{&canonical};
    auto restored = restoreSourceGraph(destination, decoded->graph, libraries);
    REQUIRE(restored);
    auto first = restored->buffers[1];
    auto second = restored->buffers[2];
    auto macro = restored->buffers[3];
    CHECK(destination.getSourceOriginalText(first) == std::string("a\r\nb\0", 5));
    CHECK(destination.getSourceOriginalText(second) == std::string("a\r\nb\0", 5));
    CHECK(destination.getSourceText(first).size() == 5);
    CHECK(destination.getSourceText(second).size() == 6);
    CHECK(destination.getLibraryFor(second) == &canonical);
    CHECK(destination.getIncludedFrom(second) == SourceLocation(first, 0));
    CHECK(destination.getMacroName(SourceLocation(macro, 0)) == "MACRO");
    CHECK(restored->getLocation(*reference) == SourceLocation(second, 3));
    CHECK(restored->getLocation(*noLocation) == SourceLocation::NoLocation);
    CHECK(destination.getLineNumber(SourceLocation(first, 3)) == 40);
    CHECK(destination.getDiagnosticDirectives(first)[0].name == "width-expand");
    decoded = DecodedSourceGraph{};
    CHECK(destination.getMacroName(SourceLocation(macro, 0)) == "MACRO");
    CHECK(destination.getDiagnosticDirectives(first)[0].name == "width-expand");
}

TEST_CASE("Source graph decoder accepts sparse and forward wire identities", "[slcu]") {
    auto encoded = sourceFixture();
    auto remap = [](uint64_t id) {
        return id == 1 ? uint64_t(100) : id == 2 ? uint64_t(17) : UINT64_MAX;
    };
    for (auto& item : encoded.records) {
        if (item.kind == RecordKind::SourceOccurrence || item.kind == RecordKind::MacroExpansion)
            item.id = remap(item.id);
        else if (item.kind == RecordKind::SourceLocation) {
            auto value = decodeSourceLocation(item.payload);
            REQUIRE(value);
            if (!value->noLocation)
                value->source.value = remap(value->source.value);
            item.payload = encodeSourceLocation(*value);
        }
        else if (item.kind == RecordKind::SourceRoots) {
            auto value = decodeSourceRoots(item.payload);
            REQUIRE(value);
            for (auto& root : value->roots)
                root.value = remap(root.value);
            item.payload = encodeSourceRoots(*value);
        }
    }
    auto decoded = decodeSourceGraph(image(encoded));
    REQUIRE(decoded);
    CHECK(decoded->sourceIds.at(100) == 1);
    CHECK(decoded->sourceIds.at(17) == 2);
    CHECK(decoded->sourceIds.at(UINT64_MAX) == 3);
    auto macroReference = decoded->getLocation(encoded.locations[4]);
    REQUIRE(macroReference);
    CHECK(macroReference->source == 3);
    CHECK(decoded->graph.roots == std::vector<uint64_t>{3, 1, 2, 3});
    auto position = decoded->getLocation(encoded.locations[0]);
    REQUIRE(position);
    CHECK(position->source == 2);
    CHECK(position->offset == 3);
}

TEST_CASE("Source graph decoder rejects cross-record corruption and limits", "[slcu]") {
    auto valid = sourceFixture();
    for (int field = 0; field < 4; field++) {
        auto corrupted = valid;
        auto& item = record(corrupted, RecordKind::SourceOccurrence);
        auto value = decodeSourceOccurrence(item.payload);
        REQUIRE(value);
        if (field == 0)
            value->blob = {999};
        if (field == 1)
            value->name = {999};
        if (field == 2)
            value->includedFrom = {999};
        if (field == 3)
            value->library = {999};
        item.payload = encodeSourceOccurrence(*value);
        CHECK_FALSE(decodeSourceGraph(image(corrupted)));
    }
    {
        auto corrupted = valid;
        auto& item = record(corrupted, RecordKind::SourceLocation);
        auto value = decodeSourceLocation(item.payload);
        REQUIRE(value);
        value->source = {999};
        item.payload = encodeSourceLocation(*value);
        CHECK_FALSE(decodeSourceGraph(image(corrupted)));
        value->source = {UINT64_MAX};
        item.payload = encodeSourceLocation(*value);
        CHECK_FALSE(decodeSourceGraph(image(corrupted)));
    }
    {
        auto corrupted = valid;
        auto& item = record(corrupted, RecordKind::SourceOccurrence);
        auto value = decodeSourceOccurrence(item.payload);
        REQUIRE(value);
        value->includedFrom = corrupted.locations[4]; // parent -> macro -> child -> parent
        item.payload = encodeSourceOccurrence(*value);
        CHECK_FALSE(decodeSourceGraph(image(corrupted)));
    }
    {
        auto corrupted = valid;
        record(corrupted, RecordKind::SourceBlob).payload = encodeSourceBlob("no final NUL");
        CHECK_FALSE(decodeSourceGraph(image(corrupted)));
    }
    {
        auto corrupted = valid;
        auto& item = record(corrupted, RecordKind::SourceOccurrence);
        auto value = decodeSourceOccurrence(item.payload);
        REQUIRE(value);
        value->lineDirectives[0].lineInFile = 999;
        item.payload = encodeSourceOccurrence(*value);
        CHECK_FALSE(decodeSourceGraph(image(corrupted)));
    }
    {
        auto corrupted = valid;
        auto it = std::ranges::find(corrupted.records, RecordKind::SourceRoots, &OwnedRecord::kind);
        corrupted.records.erase(it);
        CHECK_FALSE(decodeSourceGraph(image(corrupted)));
    }
    {
        auto corrupted = valid;
        auto& item = record(corrupted, RecordKind::SourceLocation);
        auto value = decodeSourceLocation(item.payload);
        REQUIRE(value);
        value->offset = uint64_t(1) << 40;
        item.payload = encodeSourceLocation(*value);
        CHECK_FALSE(decodeSourceGraph(image(corrupted)));
    }
    auto bytes = image(valid);
    SourceGraphLimits limits;
    limits.maxBytes = 1;
    CHECK_FALSE(decodeSourceGraph(bytes, {}, limits));
    limits = {};
    limits.maxSources = 2;
    CHECK_FALSE(decodeSourceGraph(bytes, {}, limits));
    limits = {};
    limits.maxDepth = 2;
    CHECK_FALSE(decodeSourceGraph(bytes, {}, limits));
}

TEST_CASE("Preprocessor source provenance survives a complete byte image round trip", "[slcu]") {
    SourceManager source;
    auto tree = syntax::SyntaxTree::fromText(R"(
`define INNER(x) ((x) + 1)
`define OUTER(x) `INNER(x)
`define JOIN(a,b) a``b
`define STRING(x) `"x`"
module m;
    int a = `OUTER(2);
    int `JOIN(b,c);
    string text = `STRING(abc);
    string filename = `__FILE__;
    int line = `__LINE__;
endmodule
)",
                                             source, "graph源.sv");
    REQUIRE(tree->diagnostics().empty());
    auto buffers = source.getAllBuffers();
    auto captured = captureSourceGraph(source, buffers);
    REQUIRE(captured);
    std::vector<SourceReference> extra;
    for (auto buffer : buffers) {
        auto location = captured->getLocation(SourceLocation(buffer, 0));
        REQUIRE(location);
        extra.push_back(*location);
    }
    auto encoded = encodeSourceGraph(captured->graph, extra);
    REQUIRE(encoded);
    auto decoded = decodeSourceGraph(image(*encoded));
    REQUIRE(decoded);
    SourceManager destination;
    destination.assignText("unrelated", "unrelated");
    auto restored = restoreSourceGraph(destination, decoded->graph);
    REQUIRE(restored);
    for (size_t i = 0; i < buffers.size(); i++) {
        auto reference = decoded->getLocation(encoded->locations[i]);
        REQUIRE(reference);
        auto location = restored->getLocation(*reference);
        REQUIRE(location);
        CHECK(destination.getBufferKind(location->buffer()) == source.getBufferKind(buffers[i]));
        CHECK(destination.getMacroName(*location) ==
              source.getMacroName(SourceLocation(buffers[i], 0)));
        CHECK(destination.getSourceOriginalText(location->buffer()) ==
              source.getSourceOriginalText(buffers[i]));
        CHECK(destination.getLineNumber(destination.getFullyExpandedLoc(*location)) ==
              source.getLineNumber(source.getFullyExpandedLoc(SourceLocation(buffers[i], 0))));
    }
}
