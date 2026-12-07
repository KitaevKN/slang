// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BinaryIO.h"
#include "../../../source/serialization/PrimitiveRecords.h"
#include "../../../source/serialization/RecordReader.h"
#include "Test.h"

#include "slang/serialization/CompiledUnitContainer.h"
#include "slang/serialization/CompiledUnitFormat.h"

using namespace slang::serialization;

namespace {
Digest fromHex(std::string_view text) {
    Digest result{};
    auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (size_t i = 0; i < result.size(); i++)
        result[i] = uint8_t(digit(text[i * 2]) * 16 + digit(text[i * 2 + 1]));
    return result;
}

void put(std::vector<byte>& bytes, size_t offset, uint64_t value, size_t count) {
    for (size_t i = 0; i < count; i++)
        bytes[offset + i] = byte((value >> (i * 8)) & 255);
}

// Independently laid out 944-byte envelope with seventeen empty tables. This
// deliberately is not a semantic unit (there is no root or unit metadata).
std::vector<byte> envelopeFixture() {
    std::vector<byte> bytes(944);
    const std::string magic("SLCUAST\0", 8);
    for (size_t i = 0; i < 8; i++)
        bytes[i] = byte(magic[i]);
    put(bytes, 8, 1, 2);
    put(bytes, 12, 3, 4);
    put(bytes, 16, 128, 4);
    put(bytes, 20, 17, 4);
    put(bytes, 24, 128, 8);
    put(bytes, 32, 944, 8);
    for (size_t i = 0; i < 17; i++) {
        put(bytes, 128 + i * 40, i + 1, 4);
        put(bytes, 132 + i * 40, 1, 4);
        put(bytes, 136 + i * 40, 808 + i * 8, 8);
        put(bytes, 144 + i * 40, 8, 8);
    }
    // Independently calculated with Python hashlib, not computeDigest.
    auto digest = fromHex("7fa3fb9827b2de3fb08772b342e5c5248305a7dbe21398a5ddabb65f470eb9bd");
    for (size_t i = 0; i < 32; i++)
        bytes[72 + i] = byte(digest[i]);
    return bytes;
}

void resign(std::vector<byte>& bytes) {
    std::fill(bytes.begin() + 72, bytes.begin() + 104, byte{0});
    auto digest = computeDigest(bytes);
    for (size_t i = 0; i < 32; i++)
        bytes[72 + i] = byte(digest[i]);
}
} // namespace

TEST_CASE("SLCU SHA256 known vectors", "[slcu]") {
    CHECK(computeDigest({}) ==
          fromHex("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    std::string abc = "abc";
    CHECK(computeDigest(std::as_bytes(std::span(abc))) ==
          fromHex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    std::string million(1000000, 'a');
    CHECK(computeDigest(std::as_bytes(std::span(million))) ==
          fromHex("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
}

TEST_CASE("SLCU independent container envelope fixture", "[slcu]") {
    auto bytes = envelopeFixture();
    auto result = readContainerEnvelope(bytes);
    REQUIRE(result);
    CHECK(result->sections.size() == 17);
    CHECK(result->sections.front().offset == 808);
    CHECK(result->sections.back().offset == 936);
    bytes.clear();
    CHECK(result->sections.front().kind == 1);
}

TEST_CASE("SLCU corrupt envelope rejection", "[slcu]") {
    auto original = envelopeFixture();
    for (size_t length = 0; length < original.size(); length++)
        CHECK_FALSE(readContainerEnvelope(std::span(original).first(length)));

    auto mutate = [&](size_t offset, uint64_t value, size_t count, std::string_view error) {
        auto bytes = original;
        put(bytes, offset, value, count);
        resign(bytes);
        auto result = readContainerEnvelope(bytes);
        REQUIRE_FALSE(result);
        CHECK(result.error().find(error) != std::string::npos);
    };
    mutate(8, 2, 2, "version");
    mutate(12, 7, 4, "flags");
    mutate(104, 1, 1, "reserved");
    mutate(20, UINT32_MAX, 4, "count");
    mutate(24, UINT64_MAX - 7, 8, "bounds");
    mutate(128, 18, 4, "unknown required");
    mutate(168, 1, 4, "duplicate");
    mutate(132, 0, 4, "non-required");
    mutate(160, 1, 4, "reserved");
    mutate(136, UINT64_MAX - 7, 8, "bounds");
    mutate(144, UINT64_MAX, 8, "bounds");
    mutate(176, 808, 8, "overlapping");
    mutate(152, UINT64_MAX, 8, "record limit");
    mutate(808, 1, 8, "count mismatch");
}

TEST_CASE("SLCU envelope limits and digest", "[slcu]") {
    auto bytes = envelopeFixture();
    bytes[40] = byte{1};
    auto result = readContainerEnvelope(bytes);
    REQUIRE_FALSE(result);
    CHECK(result.error().find("digest") != std::string::npos);
    resign(bytes);
    REQUIRE(readContainerEnvelope(bytes));
    ContainerLimits limits;
    limits.maxBytes = 943;
    CHECK_FALSE(readContainerEnvelope(bytes, limits));
    limits.maxBytes = 944;
    limits.maxSections = 16;
    CHECK_FALSE(readContainerEnvelope(bytes, limits));
}

TEST_CASE("SLCU bounded byte cursor preserves position on failure", "[slcu]") {
    std::array<byte, 3> bytes = {byte{0x34}, byte{0x12}, byte{0}};
    slang::serialization::detail::BinaryReader reader(bytes);
    uint64_t value = 0;
    CHECK_FALSE(reader.read(value, 9));
    CHECK(reader.position() == 0);
    REQUIRE(reader.read(value, 2));
    CHECK(value == 0x1234);
    std::span<const byte> view;
    CHECK_FALSE(reader.readBytes(UINT64_MAX, view));
    CHECK(reader.position() == 2);
    REQUIRE(reader.readZeros(1));
    CHECK(reader.remaining() == 0);
}

TEST_CASE("SLCU canonical envelope writer matches independent fixture", "[slcu]") {
    std::array<byte, 8> emptyTable{};
    std::vector<SectionInput> sections;
    for (uint32_t kind = 17; kind > 0; kind--)
        sections.push_back({kind, 1, 0, emptyTable});
    auto encoded = writeContainerEnvelope(sections, {});
    REQUIRE(encoded);
    CHECK(*encoded == envelopeFixture());
    std::ranges::reverse(sections);
    CHECK(writeContainerEnvelope(sections, {}).value() == *encoded);

    ContainerLimits limits;
    limits.maxBytes = 943;
    CHECK_FALSE(writeContainerEnvelope(sections, {}, limits));
    limits.maxBytes = 944;
    CHECK(writeContainerEnvelope(sections, {}, limits));
    sections[0].recordCount = UINT64_MAX;
    CHECK_FALSE(writeContainerEnvelope(sections, {}));
    sections[0].recordCount = 0;
    sections[0].kind = 2;
    CHECK_FALSE(writeContainerEnvelope(sections, {}));
    sections.erase(sections.begin());
    CHECK_FALSE(writeContainerEnvelope(sections, {}));
}

TEST_CASE("SLCU optional sections are aligned and covered by digest", "[slcu]") {
    std::array<byte, 8> emptyTable{};
    std::array<byte, 3> extension = {byte{1}, byte{2}, byte{3}};
    std::vector<SectionInput> sections;
    for (uint32_t kind = 1; kind <= 17; kind++)
        sections.push_back({kind, 1, 0, emptyTable});
    sections.push_back({18, 0, 0, extension});
    Digest fingerprint{};
    fingerprint[0] = 123;
    auto encoded = writeContainerEnvelope(sections, fingerprint);
    REQUIRE(encoded);
    auto info = readContainerEnvelope(*encoded);
    REQUIRE(info);
    CHECK(info->compilerFingerprint == fingerprint);
    CHECK(info->sections.back().size == 3);
    CHECK(info->sections.back().offset % 8 == 0);
    REQUIRE(encoded->size() == 992);
    CHECK(encoded->back() == byte{0});
    encoded->back() = byte{1};
    resign(*encoded);
    auto invalid = readContainerEnvelope(*encoded);
    REQUIRE_FALSE(invalid);
    CHECK(invalid.error().find("padding") != std::string::npos);
    sections.back().flags = 1;
    CHECK_FALSE(writeContainerEnvelope(sections, fingerprint));
}

TEST_CASE("SLCU typed records and exact object index", "[slcu]") {
    using namespace slang::serialization::detail;
    auto validateString = +[](std::span<const byte> payload) {
        BinaryReader reader(payload);
        uint64_t length;
        return reader.read(length, 8) && length == reader.remaining();
    };
    const std::array schema = {RecordSchema{1, 2, RecordDomain::String, 1, 1, validateString}};
    std::array<std::vector<byte>, 17> tables;
    for (auto& table : tables)
        table.resize(8);
    auto& strings = tables[1];
    strings.resize(48);
    put(strings, 0, 1, 8);  // table count
    put(strings, 8, 1, 8);  // StringID
    put(strings, 16, 1, 4); // kind
    put(strings, 20, 1, 2); // schema version
    put(strings, 24, 9, 8); // payload length
    put(strings, 32, 1, 8); // string byte length
    strings[40] = byte{'a'};
    auto& index = tables[13];
    index.resize(48);
    put(index, 0, 1, 8);
    put(index, 8, 5, 4);   // domain
    put(index, 12, 2, 4);  // section
    put(index, 16, 1, 8);  // id
    put(index, 24, 8, 8);  // record offset (not payload)
    put(index, 32, 33, 8); // header + payload, excludes padding
    put(index, 40, 1, 4);  // kind
    uint64_t stringCount = 1;
    uint64_t indexCount = 1;
    auto encode = [&] {
        std::vector<SectionInput> sections;
        for (size_t i = 0; i < tables.size(); i++)
            sections.push_back(
                {uint32_t(i + 1), 1, i == 1 ? stringCount : (i == 13 ? indexCount : 0), tables[i]});
        return writeContainerEnvelope(sections, {});
    };
    auto bytes = encode();
    REQUIRE(bytes);
    auto result = readRecordTables(*bytes, schema);
    REQUIRE(result);
    REQUIRE(result->size() == 1);
    CHECK(result->front().domain == RecordDomain::String);
    CHECK(result->front().offsetInSection == 8);
    CHECK(result->front().size == 33);
    REQUIRE(readRecordTables(*bytes, getRecordSchemas()));
    CHECK_FALSE(readRecordTables(*bytes, schema, {}, sizeof(RecordDescriptor) - 1));
    CHECK_FALSE(readRecordTables(*bytes, {}));

    auto mutate = [&](size_t section, size_t offset, uint64_t value, size_t width,
                      std::string_view expected) {
        auto saved = tables[section];
        put(tables[section], offset, value, width);
        auto encoded = encode();
        REQUIRE(encoded); // Digest is regenerated; reach the deep validator.
        auto invalid = readRecordTables(*encoded, schema);
        REQUIRE_FALSE(invalid);
        CHECK(invalid.error().find(expected) != std::string::npos);
        tables[section] = std::move(saved);
    };
    mutate(1, 16, 999, 4, "unknown");
    mutate(1, 20, 2, 2, "version");
    mutate(1, 22, 1, 2, "flags");
    mutate(1, 8, 0, 8, "identity");
    mutate(1, 24, UINT64_MAX, 8, "truncated");
    mutate(1, 32, 2, 8, "payload");
    mutate(1, 41, 1, 1, "padding");
    mutate(13, 8, 13, 4, "index");
    mutate(13, 12, 9, 4, "index");
    mutate(13, 16, 2, 8, "index");
    mutate(13, 24, 32, 8, "index");
    mutate(13, 32, 40, 8, "index");
    mutate(13, 40, 2, 4, "index");
    mutate(13, 44, 1, 4, "index");
    auto wrongSection = schema;
    wrongSection[0].section = 9;
    CHECK_FALSE(readRecordTables(*bytes, wrongSection));
    auto missingRecord = schema;
    missingRecord[0].minCount = 2;
    missingRecord[0].maxCount = 2;
    CHECK_FALSE(readRecordTables(*bytes, missingRecord));
    std::array duplicateSchema = {schema[0], schema[0]};
    CHECK_FALSE(readRecordTables(*bytes, duplicateSchema));

    // Two physical records with the same (domain, id) must not be hidden by
    // two apparently matching index entries.
    auto recordCopy = std::vector<byte>(strings.begin() + 8, strings.end());
    strings.insert(strings.end(), recordCopy.begin(), recordCopy.end());
    stringCount = 2;
    put(strings, 0, stringCount, 8);
    auto indexCopy = std::vector<byte>(index.begin() + 8, index.end());
    index.insert(index.end(), indexCopy.begin(), indexCopy.end());
    indexCount = 2;
    put(index, 0, indexCount, 8);
    put(index, 64, 48, 8);
    auto twoRecords = schema;
    twoRecords[0].maxCount = 2;
    auto duplicates = encode();
    REQUIRE(duplicates);
    auto invalid = readRecordTables(*duplicates, twoRecords);
    REQUIRE_FALSE(invalid);
    CHECK(invalid.error().find("duplicate") != std::string::npos);

    put(strings, 48, 2, 8);
    put(index, 56, 2, 8);
    auto distinct = encode();
    REQUIRE(distinct);
    REQUIRE(readRecordTables(*distinct, twoRecords));
    index.resize(8);
    indexCount = 0;
    put(index, 0, 0, 8);
    auto missingIndex = encode();
    REQUIRE(missingIndex);
    invalid = readRecordTables(*missingIndex, twoRecords);
    REQUIRE_FALSE(invalid);
    CHECK(invalid.error().find("cardinality") != std::string::npos);
}

TEST_CASE("SLCU registered primitive payload schemas", "[slcu]") {
    using namespace slang::serialization::detail;
    auto schemas = getRecordSchemas();
    REQUIRE(schemas.size() == 95);
    CHECK(schemas[94].kind == uint32_t(RecordKind::MemberAccessExpression));
    CHECK(schemas[90].kind == uint32_t(RecordKind::ConcatenationExpression));
    CHECK(schemas[91].kind == uint32_t(RecordKind::ReplicationExpression));
    CHECK(schemas[92].kind == uint32_t(RecordKind::ElementSelectExpression));
    CHECK(schemas[93].kind == uint32_t(RecordKind::RangeSelectExpression));
    CHECK(schemas[89].kind == uint32_t(RecordKind::TaggedUnionExpression));
    CHECK(schemas[63].kind == uint32_t(RecordKind::PackedStructType));
    CHECK(schemas[64].kind == uint32_t(RecordKind::UnpackedStructType));
    CHECK(schemas[65].kind == uint32_t(RecordKind::PackedUnionType));
    CHECK(schemas[66].kind == uint32_t(RecordKind::UnpackedUnionType));
    CHECK(schemas[67].kind == uint32_t(RecordKind::IntegerLiteral));
    CHECK(schemas[73].kind == uint32_t(RecordKind::StringLiteral));
    CHECK(schemas[74].kind == uint32_t(RecordKind::InvalidExpression));
    CHECK(schemas[75].kind == uint32_t(RecordKind::NamedValue));
    CHECK(schemas[76].kind == uint32_t(RecordKind::DataTypeExpression));
    CHECK(schemas[77].kind == uint32_t(RecordKind::TypeReferenceExpression));
    CHECK(schemas[78].kind == uint32_t(RecordKind::BinaryExpression));
    CHECK(schemas[79].kind == uint32_t(RecordKind::UnaryExpression));
    CHECK(schemas[80].kind == uint32_t(RecordKind::ConversionExpression));
    CHECK(schemas[81].kind == uint32_t(RecordKind::ConditionalExpression));
    CHECK(schemas[82].kind == uint32_t(RecordKind::InvalidPattern));
    CHECK(schemas[87].kind == uint32_t(RecordKind::StructurePattern));
    CHECK(schemas[88].kind == uint32_t(RecordKind::PatternVar));
    CHECK(schemas[62].kind == uint32_t(RecordKind::Field));
    CHECK(schemas[61].kind == uint32_t(RecordKind::CompilationVectorState));
    CHECK(schemas[55].kind == uint32_t(RecordKind::PackedArrayType));
    CHECK(schemas[56].kind == uint32_t(RecordKind::FixedSizeUnpackedArrayType));
    CHECK(schemas[57].kind == uint32_t(RecordKind::DynamicArrayType));
    CHECK(schemas[58].kind == uint32_t(RecordKind::DPIOpenArrayType));
    CHECK(schemas[59].kind == uint32_t(RecordKind::AssociativeArrayType));
    CHECK(schemas[60].kind == uint32_t(RecordKind::QueueType));
    CHECK(schemas[54].kind == uint32_t(RecordKind::CompilationTypeState));
    CHECK(schemas[53].kind == uint32_t(RecordKind::EnumType));
    CHECK(schemas[52].kind == uint32_t(RecordKind::CompilationEnumState));
    CHECK(schemas[49].kind == uint32_t(RecordKind::EnumValue));
    CHECK(schemas[50].kind == uint32_t(RecordKind::EnumDeclaration));
    CHECK(schemas[51].kind == uint32_t(RecordKind::TransparentMember));
    CHECK(schemas[0].kind == uint32_t(RecordKind::StringBytes));
    CHECK(schemas[1].kind == uint32_t(RecordKind::IntegerValue));
    CHECK(std::string_view(recordSchemaDigest).size() == 64);
    for (auto value : {std::string(), std::string("abc"), std::string("a\0\xff", 3)}) {
        auto bytes = encodeString(value);
        REQUIRE(schemas[0].validatePayload(bytes));
        auto restored = decodeString(bytes);
        REQUIRE(restored);
        std::fill(bytes.begin(), bytes.end(), byte{255});
        CHECK(*restored == value);
        CHECK_FALSE(decodeString(bytes));
    }
    auto empty = encodeString("");
    CHECK(empty == std::vector<byte>(8));
    empty.push_back(byte{0});
    CHECK_FALSE(schemas[0].validatePayload(empty));
    CHECK_FALSE(schemas[0].validatePayload({}));
    std::array<byte, 8> excessive;
    excessive.fill(byte{255});
    CHECK_FALSE(decodeString(excessive));
    auto integer = encodeInteger("65'sbzx01"_si);
    REQUIRE(schemas[1].validatePayload(integer));
    integer[5] = byte{2};
    CHECK_FALSE(schemas[1].validatePayload(integer));
}

TEST_CASE("SLCU source blob stores exact bytes and verifies its digest", "[slcu]") {
    using namespace slang::serialization::detail;
    for (auto original :
         {std::string(), std::string("abc"), std::string("a\r\nb"), std::string("a\0", 2)}) {
        auto bytes = encodeSourceBlob(original);
        REQUIRE(bytes.size() == 40 + original.size());
        REQUIRE(getRecordSchemas()[2].validatePayload(bytes));
        auto restored = decodeSourceBlob(bytes);
        REQUIRE(restored);
        std::fill(bytes.begin(), bytes.end(), byte{255});
        CHECK(*restored == original);
        CHECK_FALSE(decodeSourceBlob(bytes));
    }
    auto bytes = encodeSourceBlob("abc");
    auto digest = fromHex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    for (size_t i = 0; i < 32; i++)
        CHECK(bytes[8 + i] == byte(digest[i]));
    for (size_t length = 0; length < bytes.size(); length++)
        CHECK_FALSE(decodeSourceBlob(std::span(bytes).first(length)));
    bytes.back() = byte{'d'};
    CHECK_FALSE(decodeSourceBlob(bytes));
}
