// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/EnumTypeRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Enum type records preserve nominal identity and integral state", "[slcu]") {
    EnumTypePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::EnumType);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.canonical = localReference(ObjectId{1});
    value.baseType = localReference(ObjectId{2});
    value.systemId = INT_MAX;
    value.bitWidth = SVInt::MAX_BITS;
    for (uint32_t flags = 0; flags < 4; flags++) {
        value.flags = flags;
        auto bytes = encodeEnumTypePayload(value);
        REQUIRE(bytes);
        REQUIRE(validateEnumTypePayload(*bytes));
        auto decoded = decodeEnumTypePayload(*bytes, {}, 1);
        REQUIRE(decoded);
        CHECK(decoded->common == value.common);
        CHECK(decoded->canonical == value.canonical);
        CHECK(decoded->baseType == value.baseType);
        CHECK(decoded->systemId == value.systemId);
        CHECK(decoded->bitWidth == value.bitWidth);
        CHECK(decoded->flags == flags);
        CHECK_FALSE(decodeEnumTypePayload(*bytes, {}, 0));
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateEnumTypePayload(std::span(*bytes).first(size)));
        for (size_t i = bytes->size() - 4; i < bytes->size(); i++) {
            auto invalid = *bytes;
            invalid[i] = byte{1};
            CHECK_FALSE(validateEnumTypePayload(invalid));
        }
        bytes->push_back(byte{0});
        CHECK_FALSE(validateEnumTypePayload(*bytes));
    }
    auto invalid = value;
    invalid.systemId = 0;
    CHECK_FALSE(encodeEnumTypePayload(invalid));
    invalid.systemId = UINT32_MAX;
    CHECK_FALSE(encodeEnumTypePayload(invalid));
    invalid = value;
    invalid.bitWidth = SVInt::MAX_BITS + 1;
    CHECK_FALSE(encodeEnumTypePayload(invalid));
    invalid = value;
    invalid.flags = 4;
    CHECK_FALSE(encodeEnumTypePayload(invalid));
    invalid = value;
    invalid.canonical = externalReference<RecordDomain::Object>(ExternalReferenceId{1});
    CHECK_FALSE(encodeEnumTypePayload(invalid));
    invalid = value;
    invalid.baseType = {};
    CHECK_FALSE(encodeEnumTypePayload(invalid));
    value.bitWidth = 0;
    REQUIRE(encodeEnumTypePayload(value));
    value.baseType = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    CHECK_FALSE(encodeEnumTypePayload(value));
    BuiltinReference builtin{RecordDomain::Object, 103};
    auto bytes = encodeEnumTypePayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateEnumTypePayload(*bytes));
    CHECK_FALSE(decodeEnumTypePayload(*bytes));
    CHECK(decodeEnumTypePayload(*bytes, std::span(&builtin, 1)));
    value.baseType = externalReference<RecordDomain::Object>(ExternalReferenceId{7});
    REQUIRE(encodeEnumTypePayload(value));
}
