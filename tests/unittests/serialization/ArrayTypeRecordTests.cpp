// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ArrayTypeRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Array type records preserve kind-specific fields and reject mismatched framing",
          "[slcu]") {
    auto kind = GENERATE(SymbolKind::PackedArrayType, SymbolKind::FixedSizeUnpackedArrayType,
                         SymbolKind::DynamicArrayType, SymbolKind::DPIOpenArrayType,
                         SymbolKind::AssociativeArrayType, SymbolKind::QueueType);
    ArrayTypePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(kind);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.canonical = localReference(ObjectId{1});
    value.elementType = localReference(ObjectId{2});
    switch (kind) {
        case SymbolKind::PackedArrayType:
            value.left = -4;
            value.right = 7;
            value.bitWidth = 12;
            value.flags = 3;
            break;
        case SymbolKind::FixedSizeUnpackedArrayType:
            value.left = INT32_MIN;
            value.right = INT32_MAX;
            value.selectableWidth = UINT64_MAX;
            value.bitstreamWidth = UINT64_MAX - 1;
            break;
        case SymbolKind::DynamicArrayType:
            break;
        case SymbolKind::DPIOpenArrayType:
            value.flags = 1;
            break;
        case SymbolKind::AssociativeArrayType:
            value.indexType = externalReference<RecordDomain::Object>(ExternalReferenceId{7});
            break;
        case SymbolKind::QueueType:
            value.maxBound = UINT32_MAX;
            break;
        default:
            FAIL("unexpected array kind");
    }
    auto bytes = encodeArrayTypePayload(value);
    REQUIRE(bytes);
    CHECK(validateArrayTypePayload(*bytes, kind));
    auto decoded = decodeArrayTypePayload(*bytes, kind, {}, 1);
    REQUIRE(decoded);
    CHECK(decoded->common == value.common);
    CHECK(decoded->canonical == value.canonical);
    CHECK(decoded->elementType == value.elementType);
    CHECK(decoded->indexType == value.indexType);
    CHECK(decoded->left == value.left);
    CHECK(decoded->right == value.right);
    CHECK(decoded->bitWidth == value.bitWidth);
    CHECK(decoded->flags == value.flags);
    CHECK(decoded->maxBound == value.maxBound);
    CHECK(decoded->selectableWidth == value.selectableWidth);
    CHECK(decoded->bitstreamWidth == value.bitstreamWidth);
    CHECK_FALSE(decodeArrayTypePayload(*bytes, kind, {}, 0));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateArrayTypePayload(std::span(*bytes).first(size), kind));
    for (auto other :
         {SymbolKind::PackedArrayType, SymbolKind::FixedSizeUnpackedArrayType,
          SymbolKind::DynamicArrayType, SymbolKind::DPIOpenArrayType,
          SymbolKind::AssociativeArrayType, SymbolKind::QueueType, SymbolKind::EnumType}) {
        if (other != kind)
            CHECK_FALSE(validateArrayTypePayload(*bytes, other));
    }
    if (kind == SymbolKind::DPIOpenArrayType || kind == SymbolKind::QueueType) {
        for (size_t i = bytes->size() - 4; i < bytes->size(); i++) {
            auto invalid = *bytes;
            invalid[i] = byte{1};
            CHECK_FALSE(validateArrayTypePayload(invalid, kind));
        }
    }
    auto extra = *bytes;
    extra.push_back(byte{0});
    CHECK_FALSE(validateArrayTypePayload(extra, kind));
    auto invalid = value;
    if (kind == SymbolKind::AssociativeArrayType)
        invalid.maxBound = 1;
    else
        invalid.indexType = localReference(ObjectId{3});
    CHECK_FALSE(encodeArrayTypePayload(invalid));
    invalid = value;
    invalid.flags = 4;
    CHECK_FALSE(encodeArrayTypePayload(invalid));
    invalid = value;
    invalid.elementType = {};
    CHECK_FALSE(encodeArrayTypePayload(invalid));
    invalid = value;
    invalid.canonical = externalReference<RecordDomain::Object>(ExternalReferenceId{1});
    CHECK_FALSE(encodeArrayTypePayload(invalid));
    value.elementType = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    CHECK_FALSE(encodeArrayTypePayload(value));
    BuiltinReference builtin{RecordDomain::Object, 103};
    auto known = std::span(&builtin, 1);
    bytes = encodeArrayTypePayload(value, known);
    REQUIRE(bytes);
    CHECK(validateArrayTypePayload(*bytes, kind));
    CHECK_FALSE(decodeArrayTypePayload(*bytes, kind));
    CHECK(decodeArrayTypePayload(*bytes, kind, known));
}
