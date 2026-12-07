// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/EnumRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Enum value records preserve unresolved and cached identities", "[slcu]") {
    EnumValuePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::EnumValue);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.declaredType = ObjectId{2};
    value.declaration = localReference(ObjectId{3});
    value.portBackrefs = {localReference(ObjectId{4}), localReference(ObjectId{4})};
    for (auto cached : {uint64_t(0), UINT64_MAX}) {
        value.value = ValueId{cached};
        auto bytes = encodeEnumValuePayload(value);
        REQUIRE(bytes);
        CHECK(validateEnumValuePayload(*bytes));
        auto decoded = decodeEnumValuePayload(*bytes, {}, 3);
        REQUIRE(decoded);
        CHECK(decoded->common == value.common);
        CHECK(decoded->declaredType == value.declaredType);
        CHECK(decoded->declaration == value.declaration);
        CHECK(decoded->value == value.value);
        CHECK(decoded->portBackrefs == value.portBackrefs);
        CHECK_FALSE(decodeEnumValuePayload(*bytes, {}, 2));
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateEnumValuePayload(std::span(*bytes).first(size)));
        bytes->push_back(byte{0});
        CHECK_FALSE(validateEnumValuePayload(*bytes));
    }
    value.declaration = {};
    REQUIRE(encodeEnumValuePayload(value));
    value.declaredType = {};
    CHECK_FALSE(encodeEnumValuePayload(value));
    value.declaredType = ObjectId{2};
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Parameter);
    CHECK_FALSE(encodeEnumValuePayload(value));
}

TEST_CASE("Enum declaration records retain ordered values and their distinct shared type",
          "[slcu]") {
    EnumDeclarationPayload value;
    value.syntax = SyntaxId{1};
    value.scope = localReference(ObjectId{2});
    value.sharedType = ObjectId{3};
    value.values = {ObjectId{8}, ObjectId{4}};
    auto bytes = encodeEnumDeclarationPayload(value);
    REQUIRE(bytes);
    CHECK(bytes->size() == 56);
    REQUIRE(validateEnumDeclarationPayload(*bytes));
    auto decoded = decodeEnumDeclarationPayload(*bytes, {}, 2);
    REQUIRE(decoded);
    CHECK(decoded->syntax == value.syntax);
    CHECK(decoded->scope == value.scope);
    CHECK(decoded->sharedType == value.sharedType);
    CHECK(decoded->values == value.values);
    CHECK_FALSE(decodeEnumDeclarationPayload(*bytes, {}, 1));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateEnumDeclarationPayload(std::span(*bytes).first(size)));
    auto invalid = *bytes;
    invalid.push_back(byte{0});
    CHECK_FALSE(validateEnumDeclarationPayload(invalid));
    // Duplicate value identity and a shared-type/value collision are graph errors,
    // even if the bounded payload framing is well formed.
    std::copy(bytes->begin() + 40, bytes->begin() + 48, invalid.begin() + 48);
    invalid.resize(bytes->size());
    CHECK(validateEnumDeclarationPayload(invalid));
    CHECK_FALSE(decodeEnumDeclarationPayload(invalid));
    value.values[1] = value.values[0];
    CHECK_FALSE(encodeEnumDeclarationPayload(value));
    value.values[1] = value.sharedType;
    CHECK_FALSE(encodeEnumDeclarationPayload(value));
    value.values.clear();
    CHECK_FALSE(encodeEnumDeclarationPayload(value));
    value.sharedType = {};
    bytes = encodeEnumDeclarationPayload(value);
    REQUIRE(bytes);
    CHECK(bytes->size() == 40);
    REQUIRE(decodeEnumDeclarationPayload(*bytes, {}, 0));
    value.scope = {};
    CHECK_FALSE(encodeEnumDeclarationPayload(value));
}

TEST_CASE("Enum record references distinguish builtin scopes from declarations", "[slcu]") {
    BuiltinReference root{RecordDomain::Object, 1};
    EnumDeclarationPayload declaration;
    declaration.syntax = SyntaxId{1};
    declaration.scope = {ReferenceTag::Builtin, RecordDomain::Object, 1};
    CHECK_FALSE(encodeEnumDeclarationPayload(declaration));
    auto bytes = encodeEnumDeclarationPayload(declaration, std::span(&root, 1));
    REQUIRE(bytes);
    CHECK(validateEnumDeclarationPayload(*bytes));
    CHECK_FALSE(decodeEnumDeclarationPayload(*bytes));
    CHECK(decodeEnumDeclarationPayload(*bytes, std::span(&root, 1)));
    auto invalid = *bytes;
    invalid[10] = byte{1}; // Reserved reference byte.
    CHECK_FALSE(validateEnumDeclarationPayload(invalid));
    EnumValuePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::EnumValue);
    value.common.name = StringId{1};
    value.declaredType = ObjectId{2};
    value.declaration = declaration.scope;
    CHECK_FALSE(encodeEnumValuePayload(value, std::span(&root, 1)));
    value.declaration = externalReference<RecordDomain::Object>(ExternalReferenceId{7});
    bytes = encodeEnumValuePayload(value);
    REQUIRE(bytes);
    auto decoded = decodeEnumValuePayload(*bytes);
    REQUIRE(decoded);
    CHECK(decoded->declaration == value.declaration);
    value.declaration.domain = RecordDomain::Syntax;
    CHECK_FALSE(encodeEnumValuePayload(value));
}

TEST_CASE("Enum record kinds retain addressable identities in the common container", "[slcu]") {
    EnumValuePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::EnumValue);
    value.common.name = StringId{1};
    value.declaredType = ObjectId{2};
    value.declaration = localReference(ObjectId{3});
    EnumDeclarationPayload declaration;
    declaration.syntax = SyntaxId{1};
    declaration.scope = localReference(ObjectId{4});
    declaration.sharedType = ObjectId{5};
    declaration.values = {ObjectId{6}};
    auto valueBytes = encodeEnumValuePayload(value);
    auto declarationBytes = encodeEnumDeclarationPayload(declaration);
    REQUIRE(valueBytes);
    REQUIRE(declarationBytes);
    RecordInput records[] = {{RecordKind::EnumValue, 6, *valueBytes},
                             {RecordKind::EnumDeclaration, 3, *declarationBytes}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    auto index = view->find(RecordDomain::Object, 6);
    REQUIRE(index);
    CHECK(view->getRecords()[*index].kind == uint32_t(RecordKind::EnumValue));
    CHECK(decodeEnumValuePayload(view->getPayload(*index)));
    index = view->find(RecordDomain::Object, 3);
    REQUIRE(index);
    CHECK(view->getRecords()[*index].kind == uint32_t(RecordKind::EnumDeclaration));
    CHECK(decodeEnumDeclarationPayload(view->getPayload(*index)));
}
