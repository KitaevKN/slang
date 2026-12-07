// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationDiagnosticState.h"
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/RecordWriter.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation diagnostics retain raw groups and counters", "[slcu]") {
    Compilation destination;
    auto unit = CompilationUnitSnapshotAccess::allocate(destination,
                                                        destination.getDefaultLibrary());
    REQUIRE(unit);
    CompilationDiagnosticSnapshot state;
    auto tree = SyntaxTree::fromText("module m; endmodule");
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto sourceUnit = producer.getCompilationUnits()[0];
        auto location = tree->root().getFirstToken().location();
        auto error = findDiagnosticCode("UndeclaredIdentifier");
        auto warning = findDiagnosticCode("PreferLocalparam");
        auto note = findDiagnosticCode("NotePreviousDefinition");
        REQUIRE(error);
        REQUIRE(warning);
        REQUIRE(note);
        for (int i = 0; i < 2; i++) {
            auto& first = sourceUnit->addDiag(*error, location);
            first << "missing"sv;
            first.addNote(*note, location);
        }
        sourceUnit->addDiag(*warning, location);
        auto captured = CompilationRegistrationSnapshotAccess::captureDiagnostics(producer);
        REQUIRE(captured);
        REQUIRE(captured->diagnostics.size() == 3);
        CHECK(captured->numErrors == 1);
        CHECK(producer.hasIssuedErrors());
        state = std::move(*captured);
        for (auto& diag : state.diagnostics)
            diag.symbol = *unit;
    }
    auto invalid = state;
    invalid.numErrors = 2;
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreDiagnostics(destination, invalid));
    CHECK_FALSE(destination.hasIssuedErrors());
    auto empty = CompilationRegistrationSnapshotAccess::captureDiagnostics(destination);
    REQUIRE(empty);
    CHECK(empty->diagnostics.empty());
    Compilation foreign;
    invalid = state;
    invalid.diagnostics[0].symbol = &foreign.getRootNoFinalize();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreDiagnostics(destination, invalid));
    invalid = state;
    for (auto& diag : invalid.diagnostics) {
        if (!diag.notes.empty()) {
            diag.notes[0].symbol = &foreign.getRootNoFinalize();
            break;
        }
    }
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreDiagnostics(destination, invalid));
    {
        Compilation::DiagnosticCapture capture(destination);
        CHECK_FALSE(CompilationRegistrationSnapshotAccess::captureDiagnostics(destination));
        CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreDiagnostics(destination, state));
    }
    destination.freeze();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreDiagnostics(destination, state));
    destination.unfreeze();
    state.typoCorrections = 17;
    state.diagsDisabled = true;
    state.sawFatalError = true;
    REQUIRE(CompilationRegistrationSnapshotAccess::restoreDiagnostics(destination, state));
    state = {};
    CHECK(destination.hasIssuedErrors());
    CHECK(destination.hasFatalErrors());
    auto restored = CompilationRegistrationSnapshotAccess::captureDiagnostics(destination);
    REQUIRE(restored);
    CHECK(restored->numErrors == 1);
    CHECK(restored->typoCorrections == 17);
    CHECK(restored->diagsDisabled);
    CHECK(restored->sawFatalError);
    REQUIRE(restored->diagnostics.size() == 3);
    size_t notes = 0;
    for (auto& diag : restored->diagnostics) {
        CHECK(diag.symbol == *unit);
        CHECK_FALSE(diag.coalesceCount);
        notes += diag.notes.size();
    }
    CHECK(notes == 2);
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreDiagnostics(destination, *restored));
}

TEST_CASE("Compilation diagnostic wire validates stage framing and limits", "[slcu]") {
    CompilationDiagnosticPayload state;
    state.numErrors = 1;
    state.typoCorrections = 9;
    state.diagsDisabled = true;
    state.sawFatalError = true;
    DiagnosticNode error;
    error.phase = DiagnosticPhase::RegisteredUnit;
    error.code = "UndeclaredIdentifier";
    error.location = LocationId{1};
    error.symbol = localReference(ObjectId{7});
    error.args.emplace_back("missing"s);
    error.ranges.emplace_back(LocationId{1}, LocationId{2});
    error.notes.push_back(2);
    DiagnosticNode note;
    note.phase = DiagnosticPhase::RegisteredUnit;
    note.code = "NotePreviousDefinition";
    note.location = LocationId{2};
    state.diagnostics.nodes = {error, note};
    state.diagnostics.roots = {1};
    std::vector<std::string> strings;
    auto intern = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
        strings.emplace_back(text);
        return StringId{strings.size()};
    };
    auto resolve = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (!id.value || id.value > strings.size())
            return nonstd::make_unexpected("missing test string"s);
        return strings[size_t(id.value - 1)];
    };
    auto encoded = encodeCompilationDiagnostics(state, intern, {});
    REQUIRE(encoded);
    auto decoded = decodeCompilationDiagnostics(*encoded, resolve, {});
    REQUIRE(decoded);
    CHECK(decoded->numErrors == 1);
    CHECK(decoded->typoCorrections == 9);
    CHECK(decoded->diagsDisabled);
    CHECK(decoded->sawFatalError);
    REQUIRE(decoded->diagnostics.nodes.size() == 2);
    CHECK(decoded->diagnostics.nodes[0].notes == std::vector<uint64_t>{2});
    CHECK(decoded->diagnostics.nodes[0].symbol == error.symbol);
    for (size_t size = 0; size < encoded->size(); size++)
        CHECK_FALSE(validateCompilationDiagnosticPayload(std::span(*encoded).first(size)));
    auto bytes = *encoded;
    bytes[12] = byte{4};
    CHECK_FALSE(validateCompilationDiagnosticPayload(bytes));
    bytes = *encoded;
    bytes.push_back(byte{0});
    CHECK_FALSE(validateCompilationDiagnosticPayload(bytes));
    DiagnosticLimits limits;
    limits.maxTextBytes = encoded->size() - 1;
    CHECK_FALSE(decodeCompilationDiagnostics(*encoded, resolve, {}, limits));
    limits = {};
    limits.maxNodes = 1;
    CHECK_FALSE(decodeCompilationDiagnostics(*encoded, resolve, {}, limits));
    // Header24 + graph nodeCount8 + first node code StringID8.
    bytes = *encoded;
    bytes[40] = byte{1};
    CHECK(validateCompilationDiagnosticPayload(bytes));
    CHECK_FALSE(decodeCompilationDiagnostics(bytes, resolve, {}));
    state.diagnostics.nodes[0].phase = DiagnosticPhase::Syntax;
    CHECK_FALSE(encodeCompilationDiagnostics(state, intern, {}));
    std::array records{RecordInput{RecordKind::CompilationDiagnosticState, 0, *encoded}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    CHECK(RecordTableView::read(*image));
    std::array duplicate{records[0], records[0]};
    CHECK_FALSE(writeRecordTables(duplicate, {}));
}
