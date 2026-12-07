// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/PrimitiveRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/SourceRecords.h"
#include "Test.h"

using namespace slang::serialization::detail;

namespace {
void put(std::vector<byte>& bytes, size_t offset, uint64_t value, size_t width = 8) {
    for (size_t i = 0; i < width; i++)
        bytes[offset + i] = byte((value >> (8 * i)) & 255);
}

void checkFraming(std::vector<byte> bytes, RecordKind kind) {
    auto schemas = getRecordSchemas();
    auto it = std::find_if(schemas.begin(), schemas.end(),
                           [&](auto& schema) { return schema.kind == uint32_t(kind); });
    REQUIRE(it != schemas.end());
    REQUIRE(it->validatePayload(bytes));
    for (size_t length = 0; length < bytes.size(); length++)
        CHECK_FALSE(it->validatePayload(std::span(bytes).first(length)));
    bytes.push_back(byte{0});
    CHECK_FALSE(it->validatePayload(bytes));
}
} // namespace

TEST_CASE("Source occurrence payload has explicit portable layout", "[slcu]") {
    std::vector<byte> fixture(144);
    for (uint64_t id = 1; id <= 7; id++)
        put(fixture, size_t(id - 1) * 8, id);
    fixture[56] = byte{4};
    fixture[57] = byte{1};
    put(fixture, 64, 1);
    put(fixture, 72, 8);
    put(fixture, 80, 9);
    put(fixture, 88, 10);
    put(fixture, 96, 11);
    fixture[104] = byte{2};
    put(fixture, 112, 1);
    put(fixture, 120, 12);
    put(fixture, 128, 13);
    fixture[136] = byte{4};
    fixture[137] = byte{2};

    SourceOccurrencePayload value;
    value.blob = {1};
    value.name = {2};
    value.fullPath = {3};
    value.directory = {4};
    value.includedFrom = {5};
    value.library = {6};
    value.sortKey = 7;
    value.kind = SourceFileKind::Include;
    value.lineDirectives.push_back({{8}, {9}, 10, 11, 2});
    value.diagnosticDirectives.push_back(
        {{12}, 13, SourceDiagnosticSeverity::Fatal, SourceDiagnosticKind::WaiverEnd});
    CHECK(encodeSourceOccurrence(value) == fixture);
    auto decoded = decodeSourceOccurrence(fixture);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    checkFraming(fixture, RecordKind::SourceOccurrence);
    CHECK_FALSE(decodeSourceOccurrence(fixture, 1));
    CHECK(decodeSourceOccurrence(fixture, 2));
    for (auto offset : {0, 8, 16, 24, 72, 80, 88, 120}) {
        auto bad = fixture;
        put(bad, size_t(offset), 0);
        CHECK_FALSE(decodeSourceOccurrence(bad));
    }
    for (auto offset : {58, 63, 105, 111, 138, 143}) {
        auto bad = fixture;
        bad[size_t(offset)] = byte{1};
        CHECK_FALSE(decodeSourceOccurrence(bad));
    }
    for (auto [offset, byteValue] :
         {std::pair{56, 0}, {56, 5}, {57, 2}, {104, 3}, {136, 5}, {137, 3}}) {
        auto bad = fixture;
        bad[size_t(offset)] = byte(byteValue);
        CHECK_FALSE(decodeSourceOccurrence(bad));
    }
    for (size_t offset : {size_t(64), size_t(112)}) {
        auto bad = fixture;
        put(bad, offset, UINT64_MAX);
        CHECK_FALSE(decodeSourceOccurrence(bad));
    }
    value.includedFrom = {};
    value.library = {};
    value.lineDirectives.clear();
    value.diagnosticDirectives.clear();
    auto empty = encodeSourceOccurrence(value);
    CHECK(empty.size() == 80);
    CHECK(decodeSourceOccurrence(empty, 0));
    // Payload values own their arrays, independent of the source byte storage.
    fixture.clear();
    CHECK(decoded->lineDirectives[0].writtenName.value == 9);
}

TEST_CASE("Macro and location payloads distinguish null and NoLocation", "[slcu]") {
    MacroExpansionPayload macro{{1}, {2}, {3}, {4}, true};
    std::vector<byte> fixture(40);
    for (uint64_t id = 1; id <= 4; id++)
        put(fixture, size_t(id - 1) * 8, id);
    fixture[32] = byte{1};
    CHECK(encodeMacroExpansion(macro) == fixture);
    CHECK(decodeMacroExpansion(fixture) == macro);
    checkFraming(fixture, RecordKind::MacroExpansion);
    for (size_t offset : {size_t(0), size_t(8), size_t(16), size_t(24)}) {
        auto bad = fixture;
        put(bad, offset, 0);
        CHECK_FALSE(decodeMacroExpansion(bad));
    }
    fixture[32] = byte{2};
    CHECK_FALSE(decodeMacroExpansion(fixture));
    fixture[32] = byte{0};
    fixture[39] = byte{1};
    CHECK_FALSE(decodeMacroExpansion(fixture));

    SourceLocationPayload location{{7}, 0x0102030405060708, false};
    fixture.assign(24, byte{0});
    put(fixture, 0, 7);
    put(fixture, 8, 0x0102030405060708);
    CHECK(encodeSourceLocation(location) == fixture);
    CHECK(decodeSourceLocation(fixture) == location);
    checkFraming(fixture, RecordKind::SourceLocation);
    fixture[16] = byte{1};
    CHECK_FALSE(decodeSourceLocation(fixture));
    fixture.assign(24, byte{0});
    CHECK_FALSE(decodeSourceLocation(fixture));
    fixture[16] = byte{1};
    CHECK(decodeSourceLocation(fixture) == SourceLocationPayload{{0}, 0, true});
    fixture[16] = byte{2};
    CHECK_FALSE(decodeSourceLocation(fixture));
    fixture[16] = byte{1};
    fixture[23] = byte{1};
    CHECK_FALSE(decodeSourceLocation(fixture));
}

TEST_CASE("Source library and root arrays preserve ordering and signed priority", "[slcu]") {
    SourceLibraryPayload library{{7}, -3, true, {{8}, {9}}};
    std::vector<byte> fixture(40);
    put(fixture, 0, 7);
    put(fixture, 8, 0xfffffffd, 4);
    fixture[12] = byte{1};
    put(fixture, 16, 2);
    put(fixture, 24, 8);
    put(fixture, 32, 9);
    CHECK(encodeSourceLibrary(library) == fixture);
    CHECK(decodeSourceLibrary(fixture) == library);
    checkFraming(fixture, RecordKind::SourceLibrary);
    CHECK_FALSE(decodeSourceLibrary(fixture, 1));
    for (int32_t priority : {INT32_MIN, int32_t(-1), int32_t(0), INT32_MAX}) {
        library.priority = priority;
        CHECK(decodeSourceLibrary(encodeSourceLibrary(library)) == library);
    }
    for (size_t offset : {size_t(0), size_t(24), size_t(32)}) {
        auto bad = fixture;
        put(bad, offset, 0);
        CHECK_FALSE(decodeSourceLibrary(bad));
    }
    auto bad = fixture;
    bad[12] = byte{2};
    CHECK_FALSE(decodeSourceLibrary(bad));
    bad = fixture;
    bad[13] = byte{1};
    CHECK_FALSE(decodeSourceLibrary(bad));
    put(fixture, 16, UINT64_MAX);
    CHECK_FALSE(decodeSourceLibrary(fixture));

    SourceRootsPayload roots{{{9}, {2}, {9}}};
    fixture.assign(32, byte{0});
    put(fixture, 0, 3);
    put(fixture, 8, 9);
    put(fixture, 16, 2);
    put(fixture, 24, 9);
    CHECK(encodeSourceRoots(roots) == fixture);
    CHECK(decodeSourceRoots(fixture) == roots);
    checkFraming(fixture, RecordKind::SourceRoots);
    CHECK_FALSE(decodeSourceRoots(fixture, 2));
    put(fixture, 24, 0);
    CHECK_FALSE(decodeSourceRoots(fixture));
    put(fixture, 0, UINT64_MAX);
    CHECK_FALSE(decodeSourceRoots(fixture));
    CHECK(decodeSourceRoots(encodeSourceRoots({}), 0));
}

TEST_CASE("Registered record writer builds canonical tables and exact indexes", "[slcu]") {
    auto string = encodeString("source.sv");
    auto blob = encodeSourceBlob("module m; endmodule");
    SourceOccurrencePayload source;
    source.blob = {1};
    source.name = source.fullPath = source.directory = {1};
    auto occurrence = encodeSourceOccurrence(source);
    auto location = encodeSourceLocation({{1}, 0, false});
    auto roots = encodeSourceRoots({{{1}, {1}}});
    std::vector<RecordInput> records{{RecordKind::SourceOccurrence, 1, occurrence},
                                     {RecordKind::SourceBlob, 1, blob},
                                     {RecordKind::SourceLocation, 1, location},
                                     {RecordKind::StringBytes, 1, string},
                                     {RecordKind::SourceRoots, 0, roots}};
    auto bytes = writeRecordTables(records, {});
    REQUIRE(bytes);
    auto descriptors = readRecordTables(*bytes, getRecordSchemas());
    REQUIRE(descriptors);
    CHECK(descriptors->size() == records.size());
    std::reverse(records.begin(), records.end());
    CHECK(writeRecordTables(records, {}) == bytes);
    auto limits = slang::serialization::ContainerLimits{};
    limits.maxBytes = bytes->size() - 1;
    CHECK_FALSE(writeRecordTables(records, {}, limits));
    limits.maxBytes++;
    CHECK(writeRecordTables(records, {}, limits));
    limits.maxRecords = 8; // Five typed records and four index entries require nine.
    CHECK_FALSE(writeRecordTables(records, {}, limits));
    auto invalid = records;
    invalid.push_back(records[0]); // Repeated service record violates cardinality.
    CHECK_FALSE(writeRecordTables(invalid, {}));
    invalid = records;
    invalid.push_back(records[1]);
    CHECK_FALSE(writeRecordTables(invalid, {}));
    invalid = records;
    invalid[1].id = 0;
    CHECK_FALSE(writeRecordTables(invalid, {}));
    invalid = records;
    invalid[0].kind = RecordKind(999);
    CHECK_FALSE(writeRecordTables(invalid, {}));
    occurrence[57] = byte{2};
    CHECK_FALSE(writeRecordTables(records, {}));
}
