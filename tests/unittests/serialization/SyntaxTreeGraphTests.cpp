// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SyntaxTreeGraph.h"
#include "../../../source/serialization/SyntaxTreeSnapshot.h"
#include "Test.h"

#include "slang/diagnostics/DiagnosticEngine.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;
using namespace slang::syntax;

namespace {
std::vector<OwnedRecord> treeRecords() {
    SourceManager source;
    SourceLibrary library("design", 2);
    auto tree = SyntaxTree::fromText(R"(`define X 123
module m; localparam int P = `X; endmodule
module n; m inst(); endmodule
)",
                                     source, "tree.sv", "", {}, &library);
    REQUIRE(tree->diagnostics().empty());
    tree->isLibraryUnit = true;
    auto captured = captureSyntaxTreeGraph(*tree);
    REQUIRE(captured);
    auto encoded = encodeSyntaxTreeGraph(*captured);
    REQUIRE(encoded);
    return std::move(*encoded);
}
std::vector<byte> treeImage(const std::vector<OwnedRecord>& records) {
    std::vector<RecordInput> input;
    for (auto& record : records)
        input.push_back({record.kind, record.id, record.payload});
    auto image = writeRecordTables(input, {});
    REQUIRE(image);
    return std::move(*image);
}
} // namespace

TEST_CASE("Tree image restores root library and metadata without external root IDs", "[slcu]") {
    auto records = treeRecords();
    // Put the root at the maximum wire ID; all other node IDs remain sparse.
    uint64_t root = 0;
    for (auto& record : records) {
        if (record.kind == RecordKind::SyntaxTreeMetadata) {
            auto metadata = decodeTreeMetadata(record.payload);
            REQUIRE(metadata);
            root = metadata->root.value;
            metadata->root.value = UINT64_MAX;
            record.payload = *encodeTreeMetadata(*metadata);
        }
    }
    REQUIRE(root);
    for (auto& record : records) {
        if (record.kind == RecordKind::SyntaxNode) {
            auto node = decodeSyntax(record.payload);
            REQUIRE(node);
            if (record.id == root)
                record.id = UINT64_MAX;
            if (node->parent.value == root)
                node->parent.value = UINT64_MAX;
            record.payload = encodeSyntax(*node);
        }
    }
    auto bytes = treeImage(records);
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto decoded = decodeSyntaxTreeGraph(*view);
    if (!decoded)
        FAIL(decoded.error());
    records.clear();
    bytes.clear();
    bytes.shrink_to_fit();
    SourceManager source;
    auto libraries = decoded->graph.sources.libraries;
    std::vector<const SourceLibrary*> libraryPtrs;
    for (auto& library : libraries)
        libraryPtrs.push_back(&library);
    auto tree = restoreSyntaxTreeGraph(source, *decoded, libraryPtrs, {});
    REQUIRE(tree);
    decoded = SyntaxTreeGraph{};
    CHECK((*tree)->getSourceLibrary()->name == "design");
    CHECK((*tree)->isLibraryUnit);
    auto names = (*tree)->getMetadata().getDeclaredSymbols();
    REQUIRE(names.size() == 2);
    CHECK(names[0] == "m");
    CHECK(names[1] == "n");
    CHECK((*tree)->getMacroRefs().size() == 1);
    CHECK((*tree)->root().toString().find("123") != std::string::npos);
}

TEST_CASE("Tree image metadata rejects missing records and dangling typed references", "[slcu]") {
    auto records = treeRecords();
    auto valid = treeImage(records);
    auto checkBad = [&](const std::vector<OwnedRecord>& input) {
        auto bytes = treeImage(input);
        auto view = RecordTableView::read(bytes);
        REQUIRE(view);
        CHECK_FALSE(decodeSyntaxTreeGraph(*view));
    };
    for (auto kind : {RecordKind::SyntaxTreeMetadata, RecordKind::PreprocessorMetadata,
                      RecordKind::SyntaxOptions, RecordKind::Diagnostics}) {
        auto missing = records;
        std::erase_if(missing, [&](const auto& record) { return record.kind == kind; });
        checkBad(missing);
    }
    for (bool changeLibrary : {false, true}) {
        auto bad = records;
        for (auto& record : bad) {
            if (record.kind == RecordKind::SyntaxTreeMetadata) {
                auto metadata = decodeTreeMetadata(record.payload);
                REQUIRE(metadata);
                if (changeLibrary)
                    metadata->library.value = UINT64_MAX;
                else
                    metadata->parser.refs.push_back(metadata->root);
                record.payload = *encodeTreeMetadata(*metadata);
            }
        }
        checkBad(bad);
    }
    auto view = RecordTableView::read(valid);
    REQUIRE(view);
    SyntaxGraphLimits limits;
    limits.maxEdges = 0;
    CHECK_FALSE(decodeSyntaxTreeGraph(*view, limits));
    for (auto& record : records) {
        if (record.kind == RecordKind::SyntaxTreeMetadata) {
            for (size_t size = 0; size < record.payload.size(); size++)
                CHECK_FALSE(validateTreeMetadataPayload(std::span(record.payload).first(size)));
            auto bad = record.payload;
            bad[16] = byte{2};
            CHECK_FALSE(validateTreeMetadataPayload(bad));
            bad = record.payload;
            bad[17] = byte{1};
            CHECK_FALSE(validateTreeMetadataPayload(bad));
        }
    }
}

TEST_CASE("Tree codec captures include paths and validates before source publication", "[slcu]") {
    SyntaxTreeGraph saved;
    {
        SourceManager source;
        REQUIRE_FALSE(source.addUserDirectories(findTestDir()));
        auto tree = SyntaxTree::fromText(R"(
`define X 1
module m;
localparam string S =
`include "local.svh"
;
localparam string T =
`include "local.svh"
;
localparam int I = `X;
endmodule
)",
                                         source);
        REQUIRE(tree->diagnostics().empty());
        auto captured = captureSyntaxTreeGraph(*tree);
        REQUIRE(captured);
        saved = std::move(*captured);
    }
    auto records = encodeSyntaxTreeGraph(saved);
    REQUIRE(records);
    auto bytes = treeImage(*records);
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto decoded = decodeSyntaxTreeGraph(*view);
    REQUIRE(decoded);
    REQUIRE(decoded->preprocessor.includeDirectives.size() == 2);
    CHECK(decoded->preprocessor.includeDirectives[0].path == "local.svh");
    CHECK(decoded->preprocessor.includeDirectives[1].path == "local.svh");
    size_t pathStrings = 0;
    for (auto& record : *records) {
        if (record.kind == RecordKind::StringBytes && *decodeString(record.payload) == "local.svh")
            pathStrings++;
    }
    CHECK(pathStrings == 1);
    SourceManager source;
    auto tree = restoreSyntaxTreeGraph(source, *decoded, {}, {});
    REQUIRE(tree);
    decoded = SyntaxTreeGraph{};
    saved = {};
    bytes.clear();
    bytes.shrink_to_fit();
    records->clear();
    auto includes = (*tree)->getIncludeDirectives();
    REQUIRE(includes.size() == 2);
    CHECK(includes[0].path == "local.svh");
    CHECK(includes[0].buffer.id != includes[1].buffer.id);
    CHECK(includes[0].buffer.data == includes[1].buffer.data);
    auto recaptured = captureSyntaxTreeGraph(**tree);
    REQUIRE(recaptured);
    auto bad = *recaptured;
    bad.preprocessor.sourceBufferIds[0] = {};
    SourceManager empty;
    CHECK_FALSE(restoreSyntaxTreeGraph(empty, bad, {}, {}));
    auto first = empty.assignText("sentinel");
    CHECK(first.id.getId() == 1);
    CHECK_FALSE(encodeSyntaxTreeGraph(bad));
}

TEST_CASE("Synthetic tree library survives without source occurrences", "[slcu]") {
    SyntaxTreeGraph saved;
    {
        SourceManager source;
        SourceLibrary library("synthetic", 7);
        BumpAllocator alloc;
        auto root = alloc.emplace<IdentifierNameSyntax>(
            Token::createMissing(alloc, TokenKind::Identifier, SourceLocation::NoLocation));
        SyntaxTree tree(root, source, std::move(alloc), &library);
        auto captured = captureSyntaxTreeGraph(tree);
        REQUIRE(captured);
        saved = std::move(*captured);
    }
    REQUIRE(saved.graph.sources.sources.empty());
    REQUIRE(saved.graph.sources.libraries.size() == 1);
    CHECK(saved.tree.library.value == 1);
    auto records = encodeSyntaxTreeGraph(saved);
    REQUIRE(records);
    auto bytes = treeImage(*records);
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto decoded = decodeSyntaxTreeGraph(*view);
    REQUIRE(decoded);
    SourceManager source;
    SourceLibrary canonical("synthetic", 7);
    std::array<const SourceLibrary*, 1> libraries{&canonical};
    auto tree = restoreSyntaxTreeGraph(source, *decoded, libraries, {});
    REQUIRE(tree);
    CHECK((*tree)->getSourceLibrary() == &canonical);
    CHECK((*tree)->getSourceBufferIds().empty());
    CHECK((*tree)->root().getFirstToken().isMissing());
}

TEST_CASE("Tree image retains syntax options without caller reconstruction", "[slcu]") {
    std::vector<byte> bytes;
    {
        SourceManager source;
        std::string group = "my_comment_group";
        std::string end = "my_comment_end";
        LexerOptions lexer;
        lexer.maxErrors = 9;
        lexer.commentHandlers[group]["off"] = {CommentHandler::TranslateOff, end};
        PreprocessorOptions pp;
        pp.predefines = {"X=42"};
        pp.ignoreDirectives = {"custom"};
        ParserOptions parser;
        parser.maxRecursionDepth = 99;
        auto tree = SyntaxTree::fromText("module m; localparam int P = `X; endmodule", source,
                                         "options.sv", "", Bag(lexer, pp, parser));
        REQUIRE(tree->diagnostics().empty());
        auto captured = captureSyntaxTreeGraph(*tree);
        REQUIRE(captured);
        auto records = encodeSyntaxTreeGraph(*captured);
        REQUIRE(records);
        bytes = treeImage(*records);
    }
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto decoded = decodeSyntaxTreeGraph(*view);
    REQUIRE(decoded);
    auto encodedAgain = encodeSyntaxTreeGraph(*decoded);
    REQUIRE(encodedAgain);
    CHECK(treeImage(*encodedAgain) == bytes);
    SourceManager source;
    auto tree = restoreSyntaxTreeGraph(source, *decoded, {}, {});
    REQUIRE(tree);
    decoded = SyntaxTreeGraph{};
    bytes.clear();
    bytes.shrink_to_fit();
    auto& options = (*tree)->options();
    auto lexer = options.get<LexerOptions>();
    REQUIRE(lexer);
    CHECK(lexer->maxErrors == 9);
    CHECK(lexer->commentHandlers.at("my_comment_group").at("off").endRegion == "my_comment_end");
    auto pp = options.get<PreprocessorOptions>();
    REQUIRE(pp);
    CHECK(pp->predefines == std::vector<std::string>{"X=42"});
    CHECK(pp->ignoreDirectives.contains("custom"));
    auto parser = options.get<ParserOptions>();
    REQUIRE(parser);
    CHECK(parser->maxRecursionDepth == 99);
    CHECK((*tree)->root().toString().find("42") != std::string::npos);
}

TEST_CASE("Tree image retains diagnostics values ranges notes and macro-only provenance",
          "[slcu]") {
    std::vector<byte> bytes;
    auto code = DiagCode::KnownCodes.front();
    {
        SourceManager source;
        auto tree = SyntaxTree::fromText("module m; endmodule", source, "tree.sv");
        REQUIRE(tree->diagnostics().empty());
        auto definition = source.assignText("definition.svh", "macro_body");
        auto caller = source.assignText("caller.sv", "`MACRO\n");
        SourceLocation original(definition.id, 2), begin(caller.id, 0), end(caller.id, 6);
        auto expanded = source.createExpansionLoc(original, SourceRange(begin, end), "MACRO"sv);
        Diagnostic diagnostic(code, expanded);
        diagnostic.args.emplace_back(std::string("a\0b", 3));
        ConstantValue::Elements elements;
        elements.emplace_back(SVInt::fromString("129'sh123xz"));
        elements.emplace_back(std::string("nested"));
        diagnostic.args.emplace_back(ConstantValue(std::move(elements)));
        diagnostic.ranges.emplace_back(expanded, expanded + 2);
        diagnostic.coalesceCount = 0;
        diagnostic.notes.emplace_back(code, original);
        diagnostic.notes.back().args.emplace_back(uint64_t(42));
        tree->diagnostics().push_back(std::move(diagnostic));
        auto captured = captureSyntaxTreeGraph(*tree);
        REQUIRE(captured);
        REQUIRE(captured->diagnostics.nodes.size() == 2);
        auto records = encodeSyntaxTreeGraph(*captured);
        REQUIRE(records);
        bytes = treeImage(*records);
    }
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto decoded = decodeSyntaxTreeGraph(*view);
    if (!decoded)
        FAIL(decoded.error());
    SourceManager source;
    source.assignText("padding", "unrelated");
    auto tree = restoreSyntaxTreeGraph(source, *decoded, {});
    REQUIRE(tree);
    decoded = SyntaxTreeGraph{};
    bytes.clear();
    bytes.shrink_to_fit();
    auto& diagnostics = (*tree)->diagnostics();
    REQUIRE(diagnostics.size() == 1);
    auto& diagnostic = diagnostics[0];
    CHECK(diagnostic.code == code);
    CHECK(source.getMacroName(diagnostic.location) == "MACRO");
    CHECK(source.getFileName(source.getFullyOriginalLoc(diagnostic.location)) == "definition.svh");
    CHECK(source.getColumnNumber(source.getFullyOriginalLoc(diagnostic.location)) == 3);
    CHECK(source.getFileName(source.getFullyExpandedLoc(diagnostic.location)) == "caller.sv");
    REQUIRE(diagnostic.args.size() == 2);
    CHECK(std::get<std::string>(diagnostic.args[0]) == std::string("a\0b", 3));
    auto& value = std::get<ConstantValue>(diagnostic.args[1]);
    REQUIRE(value.isUnpacked());
    REQUIRE(value.elements().size() == 2);
    CHECK(exactlyEqual(value.elements()[0].integer(), SVInt::fromString("129'sh123xz")));
    CHECK(value.elements()[1].str() == "nested");
    REQUIRE(diagnostic.ranges.size() == 1);
    CHECK(diagnostic.ranges[0].start() == diagnostic.location);
    CHECK(diagnostic.ranges[0].end() == diagnostic.location + 2);
    REQUIRE(diagnostic.coalesceCount);
    CHECK(*diagnostic.coalesceCount == 0);
    REQUIRE(diagnostic.notes.size() == 1);
    CHECK(source.getFileName(diagnostic.notes[0].location) == "definition.svh");
    CHECK(std::get<uint64_t>(diagnostic.notes[0].args[0]) == 42);
}

TEST_CASE("Tree image replays real parser and lexer diagnostics with identical source reports",
          "[slcu]") {
    std::vector<byte> bytes;
    std::string expected;
    {
        SourceManager source;
        auto tree =
            SyntaxTree::fromText("`define BAD 4'b2\nmodule m; localparam P = `BAD; endmodule\n",
                                 source, "diagnostic.sv");
        REQUIRE_FALSE(tree->diagnostics().empty());
        expected = DiagnosticEngine::reportAll(source, tree->diagnostics());
        auto captured = captureSyntaxTreeGraph(*tree);
        REQUIRE(captured);
        auto records = encodeSyntaxTreeGraph(*captured);
        REQUIRE(records);
        bytes = treeImage(*records);
    }
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto decoded = decodeSyntaxTreeGraph(*view);
    if (!decoded)
        FAIL(decoded.error());
    SourceManager source;
    auto restored = restoreSyntaxTreeGraph(source, *decoded, {});
    REQUIRE(restored);
    CHECK(DiagnosticEngine::reportAll(source, (*restored)->diagnostics()) == expected);
    auto invalid = *decoded;
    invalid.diagnostics.nodes[0].location = LocationId{UINT64_MAX};
    CHECK_FALSE(validateSyntaxTreeGraph(invalid));
    invalid = *decoded;
    invalid.diagnostics.nodes[0].args.emplace_back(ValueId{UINT64_MAX});
    CHECK_FALSE(validateSyntaxTreeGraph(invalid));
    invalid = *decoded;
    invalid.diagnostics.nodes[0].phase = DiagnosticPhase::RegisteredUnit;
    CHECK_FALSE(validateSyntaxTreeGraph(invalid));
}

TEST_CASE("Tree raw warnings replay receiving policy and saved source suppression", "[slcu]") {
    for (bool suppress : {false, true}) {
        std::vector<byte> bytes;
        {
            SourceManager source;
            std::string text = suppress ? "`pragma diagnostic ignore=\"-Wunknown-escape-code\"\n"
                                        : "";
            text += R"(module m; localparam string S = "\q"; endmodule)";
            auto tree = SyntaxTree::fromText(text, source, "warning.sv");
            REQUIRE(tree->diagnostics().size() == 1);
            CHECK(getDefaultSeverity(tree->diagnostics()[0].code) == DiagnosticSeverity::Warning);
            auto captured = captureSyntaxTreeGraph(*tree);
            REQUIRE(captured);
            auto records = encodeSyntaxTreeGraph(*captured);
            REQUIRE(records);
            bytes = treeImage(*records);
        }
        auto view = RecordTableView::read(bytes);
        REQUIRE(view);
        auto decoded = decodeSyntaxTreeGraph(*view);
        REQUIRE(decoded);
        SourceManager source;
        auto tree = restoreSyntaxTreeGraph(source, *decoded, {});
        REQUIRE(tree);
        REQUIRE((*tree)->diagnostics().size() == 1);
        for (bool warningsAsErrors : {false, true}) {
            DiagnosticEngine engine(source);
            engine.setWarningsAsErrors(warningsAsErrors);
            REQUIRE(engine.setMappingsFromPragmas().empty());
            engine.issue((*tree)->diagnostics());
            CHECK(engine.getNumErrors() == (!suppress && warningsAsErrors ? 1 : 0));
            CHECK(engine.getNumWarnings() == (!suppress && !warningsAsErrors ? 1 : 0));
        }
        DiagnosticEngine ignored(source);
        ignored.setIgnoreAllWarnings(true);
        ignored.issue((*tree)->diagnostics());
        CHECK(ignored.getNumErrors() == 0);
        CHECK(ignored.getNumWarnings() == 0);
    }
}
