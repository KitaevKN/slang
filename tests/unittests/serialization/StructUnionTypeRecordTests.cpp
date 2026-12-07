// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/StructUnionTypeRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Struct and union records validate concrete state fields and limits", "[slcu]") {
    auto kind = GENERATE(SymbolKind::PackedStructType, SymbolKind::UnpackedStructType,
                         SymbolKind::PackedUnionType, SymbolKind::UnpackedUnionType);
    bool packed = kind == SymbolKind::PackedStructType || kind == SymbolKind::PackedUnionType;
    StructUnionTypePayload payload;
    payload.common.kind = *WireEnum<SymbolKind>::encode(kind);
    payload.common.name = StringId{1};
    payload.canonical = localReference(ObjectId{1});
    payload.systemId = 42;
    if (packed) {
        payload.bitWidth = 19;
        payload.flags = 3;
        if (kind == SymbolKind::PackedUnionType) {
            payload.flags |= 4;
            payload.tagBits = 2;
        }
    }
    else {
        payload.selectableWidth = 17;
        payload.bitstreamWidth = 19;
        payload.fields = {localReference(ObjectId{2}), localReference(ObjectId{3})};
        if (kind == SymbolKind::UnpackedUnionType)
            payload.flags = 4;
    }
    auto encoded = encodeStructUnionTypePayload(payload);
    REQUIRE(encoded);
    auto decoded = decodeStructUnionTypePayload(*encoded, kind);
    REQUIRE(decoded);
    CHECK(decoded->systemId == payload.systemId);
    CHECK(decoded->flags == payload.flags);
    CHECK(decoded->bitWidth == payload.bitWidth);
    CHECK(decoded->tagBits == payload.tagBits);
    CHECK(decoded->fields == payload.fields);
    CHECK(decoded->selectableWidth == payload.selectableWidth);
    CHECK(decoded->bitstreamWidth == payload.bitstreamWidth);
    for (size_t size = 0; size < encoded->size(); size++)
        CHECK_FALSE(decodeStructUnionTypePayload(std::span(*encoded).first(size), kind));
    auto wrongKind = packed ? SymbolKind::UnpackedStructType : SymbolKind::PackedStructType;
    CHECK_FALSE(decodeStructUnionTypePayload(*encoded, wrongKind));
    if (!packed) {
        CHECK_FALSE(decodeStructUnionTypePayload(*encoded, kind, {}, 1));
        CHECK(decodeStructUnionTypePayload(*encoded, kind, {}, 2));
        auto invalid = payload;
        invalid.fields[1] = invalid.fields[0];
        CHECK_FALSE(encodeStructUnionTypePayload(invalid));
        invalid.fields[1] = {};
        CHECK_FALSE(encodeStructUnionTypePayload(invalid));
    }
    encoded->push_back(byte{0});
    CHECK_FALSE(decodeStructUnionTypePayload(*encoded, kind));
    for (auto id : {0u, uint32_t(INT_MAX) + 1}) {
        auto invalid = payload;
        invalid.systemId = id;
        CHECK_FALSE(encodeStructUnionTypePayload(invalid));
    }
    auto invalid = payload;
    invalid.canonical = {};
    CHECK_FALSE(encodeStructUnionTypePayload(invalid));
    invalid = payload;
    invalid.flags |= 16;
    CHECK_FALSE(encodeStructUnionTypePayload(invalid));
    invalid = payload;
    invalid.bitWidth = uint32_t(SVInt::MAX_BITS) + 1;
    CHECK_FALSE(encodeStructUnionTypePayload(invalid));
    invalid = payload;
    if (packed)
        invalid.selectableWidth = 1;
    else
        invalid.tagBits = 1;
    CHECK_FALSE(encodeStructUnionTypePayload(invalid));
}
