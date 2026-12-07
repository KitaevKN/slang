// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/AttributeRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/serialization/CompiledUnitFormat.h"

using namespace slang::serialization;
using namespace slang::serialization::detail;

namespace {
AttributePayload constantAttribute() {
    AttributePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Attribute);
    value.common.name = StringId{1};
    value.value = ValueId{9};
    return value;
}
} // namespace

TEST_CASE("Attribute object records participate in section and identity indexes", "[slcu]") {
    auto value = constantAttribute();
    auto payload = encodeAttributePayload(value);
    REQUIRE(payload);
    CHECK(payload->size() == 120);
    auto name = encodeString("keep");
    auto integer = encodeInteger(SVInt(32, 7, true));
    RecordInput records[] = {{RecordKind::Attribute, UINT64_MAX, *payload},
                             {RecordKind::StringBytes, 1, name},
                             {RecordKind::IntegerValue, 9, integer}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    auto index = view->find(RecordDomain::Object, UINT64_MAX);
    REQUIRE(index);
    CHECK(view->getRecords()[*index].section == 7);
    CHECK(view->getRecords()[*index].kind == uint32_t(RecordKind::Attribute));
    auto restored = decodeAttributePayload(view->getPayload(*index));
    REQUIRE(restored);
    CHECK(*restored == value);
}

TEST_CASE("Attribute records retain deferred cached and lookup context states", "[slcu]") {
    auto value = constantAttribute();
    value.expression = SyntaxId{3};
    value.symbol = {ReferenceTag::Local, RecordDomain::Object, 2};
    value.lookupIndex = UINT32_MAX;
    auto bytes = encodeAttributePayload(value);
    REQUIRE(bytes);
    auto decoded = decodeAttributePayload(*bytes);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    value.value = {};
    value.symbol = {};
    value.scope = {ReferenceTag::External, RecordDomain::Object, UINT64_MAX};
    value.lookupScope = {ReferenceTag::Builtin, RecordDomain::Object, 77};
    BuiltinReference builtins[] = {{RecordDomain::Object, 77}};
    CHECK_FALSE(encodeAttributePayload(value));
    bytes = encodeAttributePayload(value, builtins);
    REQUIRE(bytes);
    CHECK(validateAttributePayload(*bytes));
    CHECK_FALSE(decodeAttributePayload(*bytes));
    decoded = decodeAttributePayload(*bytes, builtins);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    value.common.attributes = {{ReferenceTag::Local, RecordDomain::Object, 20}};
    bytes = encodeAttributePayload(value, builtins);
    REQUIRE(bytes);
    CHECK_FALSE(decodeAttributePayload(*bytes, builtins, 0));
    REQUIRE(decodeAttributePayload(*bytes, builtins, 1));
}

TEST_CASE("Attribute payload rejects malformed common and deferred state", "[slcu]") {
    auto value = constantAttribute();
    auto bytes = encodeAttributePayload(value);
    REQUIRE(bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateAttributePayload(std::span(*bytes).first(size)));
    for (size_t offset : {size_t(0), size_t(8), size_t(12), size_t(48), size_t(50), size_t(116)}) {
        auto invalid = *bytes;
        invalid[offset] = byte{0xff};
        CHECK_FALSE(validateAttributePayload(invalid));
    }
    value.value = {};
    CHECK_FALSE(encodeAttributePayload(value));
    value.expression = SyntaxId{3};
    CHECK_FALSE(encodeAttributePayload(value));
    value.symbol = {ReferenceTag::Local, RecordDomain::Object, 2};
    value.scope = value.symbol;
    CHECK_FALSE(encodeAttributePayload(value));
    value.scope = {};
    REQUIRE(encodeAttributePayload(value));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    CHECK_FALSE(encodeAttributePayload(value));
}
