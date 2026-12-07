// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitCodec.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation unit codec restores declaration state into a canonical library", "[slcu]") {
    auto tree = SyntaxTree::fromText("timeunit 10ns; timeprecision 1ps; int value;");
    std::vector<SourceLocation> locations;
    CompilationUnitSnapshot original;
    std::vector<byte> bytes;
    const SyntaxNode* savedSyntax = nullptr;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto unit = producer.getCompilationUnits()[0];
        original = CompilationUnitSnapshotAccess::capture(*unit);
        auto string = [](std::string_view value) -> nonstd::expected<StringId, std::string> {
            CHECK(value.empty());
            return StringId{1};
        };
        auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
            locations.push_back(value);
            return LocationId{locations.size()};
        };
        auto syntax = [&](const SyntaxNode& value) -> nonstd::expected<SyntaxId, std::string> {
            savedSyntax = &value;
            return SyntaxId{1};
        };
        auto symbol = [](const Symbol&) -> nonstd::expected<Reference, std::string> {
            FAIL("unexpected attribute edge");
            return Reference{};
        };
        auto library = [&](const SourceLibrary& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == &producer.getDefaultLibrary());
            return Reference{ReferenceTag::Local, RecordDomain::Library, 1};
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        auto payload = captureCompilationUnit(producer, *unit, context, library);
        REQUIRE(payload);
        auto encoded = encodeCompilationUnitPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    Compilation destination;
    auto string = [](StringId id) -> nonstd::expected<std::string_view, std::string> {
        CHECK(id.value == 1);
        return std::string_view{};
    };
    bool missingLocation = false;
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        if (missingLocation || !id.value || id.value > locations.size())
            return nonstd::make_unexpected("missing location"s);
        return locations[size_t(id.value - 1)];
    };
    auto syntax = [&](SyntaxId) { return savedSyntax; };
    auto symbol = [](const Reference&) -> const Symbol* { return nullptr; };
    bool missingLibrary = false;
    auto library = [&](const Reference& ref) -> const SourceLibrary* {
        CHECK(ref.value == 1);
        return missingLibrary ? nullptr : &destination.getDefaultLibrary();
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto payload = decodeCompilationUnitPayload(bytes);
    REQUIRE(payload);
    missingLibrary = true;
    CHECK_FALSE(restoreCompilationUnit(destination, *payload, context, library));
    missingLibrary = false;
    missingLocation = true;
    CHECK_FALSE(restoreCompilationUnit(destination, *payload, context, library));
    missingLocation = false;
    auto restored = restoreCompilationUnit(destination, *payload, context, library);
    REQUIRE(restored);
    CHECK(&(*restored)->sourceLibrary == &destination.getDefaultLibrary());
    CHECK((*restored)->getFirstMember() == nullptr);
    CHECK((*restored)->getWildcardImportData() == nullptr);
    CHECK(destination.getCompilationUnits().empty());
    auto again = CompilationUnitSnapshotAccess::capture(**restored);
    CHECK(again.timeScale == original.timeScale);
    CHECK(again.unitsRange == original.unitsRange);
    CHECK(again.precisionRange == original.precisionRange);
    CHECK(again.anyMembers == original.anyMembers);
    CHECK(again.usesTimeScale == original.usesTimeScale);
    CHECK(again.syntax == original.syntax);
}
