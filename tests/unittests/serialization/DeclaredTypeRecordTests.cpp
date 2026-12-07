// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeRecords.h"
#include "../../../source/serialization/ParameterSymbolRecords.h"
#include "../../../source/serialization/SourceGraphCodec.h"
#include "../../../source/serialization/SyntaxTreeRecords.h"
#include "../../../source/serialization/TypeAliasRecords.h"
#include "../../../source/serialization/TypeParameterRecords.h"
#include "../../../source/serialization/VariableRecords.h"
#include "SlcuWireEnums.h"
#include <catch2/catch_test_macros.hpp>

using namespace slang;
using namespace slang::serialization::detail;

namespace {
DeclaredTypePayload makeDeclaredType() {
    DeclaredTypePayload value;
    value.parent = {ReferenceTag::Local, RecordDomain::Object, UINT64_MAX};
    value.type = {ReferenceTag::Builtin, RecordDomain::Object, 7};
    value.flags = (1u << 20) - 1;
    value.overrideIndex = (1u << 30) - 1;
    value.typeSyntax = SyntaxId{9};
    value.dimensions = {ReferenceTag::Local, RecordDomain::Object, 10};
    value.initializerSyntax = SyntaxId{11};
    value.initializerLocation = LocationId{UINT64_MAX};
    return value;
}
const BuiltinReference builtins[] = {{RecordDomain::Object, 7}};
} // namespace

TEST_CASE("Declared type payload preserves explicit state and typed identities", "[slcu]") {
    auto value = makeDeclaredType();
    auto bytes = encodeDeclaredTypePayload(value, builtins);
    REQUIRE(bytes);
    REQUIRE(bytes->size() == 120);
    CHECK((*bytes)[9] == byte{1});
    CHECK((*bytes)[16] == byte{1});
    CHECK((*bytes)[32] == byte{2});
    CHECK((*bytes)[112] == byte{0xff});
    CHECK(validateDeclaredTypePayload(*bytes));
    auto decoded = decodeDeclaredTypePayload(*bytes, builtins);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    CHECK_FALSE(decodeDeclaredTypePayload(*bytes));
    CHECK_FALSE(encodeDeclaredTypePayload(value));
    value.type = {};
    value.hasLink = true;
    value.typeSyntax = {};
    value.link = {ReferenceTag::External, RecordDomain::Object, UINT64_MAX};
    value.initializerState = DeclaredTypePayload::InitializerState::Expression;
    value.initializer = {ReferenceTag::Local, RecordDomain::Object, 99};
    bytes = encodeDeclaredTypePayload(value);
    REQUIRE(bytes);
    decoded = decodeDeclaredTypePayload(*bytes);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    value.initializer = {};
    value.initializerState = DeclaredTypePayload::InitializerState::Absent;
    bytes = encodeDeclaredTypePayload(value);
    REQUIRE(bytes);
    decoded = decodeDeclaredTypePayload(*bytes);
    REQUIRE(decoded);
    CHECK(*decoded == value);
}

TEST_CASE("Declared type record rejects truncation flags padding and invalid references",
          "[slcu]") {
    auto bytes = encodeDeclaredTypePayload(makeDeclaredType(), builtins);
    REQUIRE(bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateDeclaredTypePayload(std::span(*bytes).first(size)));
    auto changed = *bytes;
    changed.push_back(byte{0});
    CHECK_FALSE(validateDeclaredTypePayload(changed));
    for (auto offset : {3, 7, 8, 9, 10, 15, 16, 17, 18, 33, 39}) {
        changed = *bytes;
        changed[size_t(offset)] = byte{0xff};
        CHECK_FALSE(validateDeclaredTypePayload(changed));
    }
    changed = *bytes;
    changed[9] = byte{3}; // A bound initializer requires an expression reference.
    CHECK_FALSE(validateDeclaredTypePayload(changed));
    changed = *bytes;
    changed[8] = byte{1}; // A link cannot also have type syntax.
    CHECK_FALSE(validateDeclaredTypePayload(changed));
    changed = *bytes;
    changed[16] = byte{3}; // Parent ownership must be local.
    CHECK_FALSE(validateDeclaredTypePayload(changed));
    changed = *bytes;
    changed[33] = byte(RecordDomain::Value);
    CHECK_FALSE(validateDeclaredTypePayload(changed));
}

TEST_CASE("Declared type writer validates inactive fields and states", "[slcu]") {
    auto value = makeDeclaredType();
    value.type = {};
    value.initializer = {ReferenceTag::Local, RecordDomain::Object, 3};
    CHECK_FALSE(encodeDeclaredTypePayload(value));
    value.initializerState = DeclaredTypePayload::InitializerState::Expression;
    REQUIRE(encodeDeclaredTypePayload(value));
    value.initializer.tag = ReferenceTag::Builtin;
    value.initializer.value = 7;
    CHECK_FALSE(encodeDeclaredTypePayload(value, builtins));
    value.initializer = {};
    value.initializerState = DeclaredTypePayload::InitializerState::Absent;
    value.link = {ReferenceTag::Local, RecordDomain::Object, 2};
    CHECK_FALSE(encodeDeclaredTypePayload(value));
    value.link = {};
    value.flags = 1u << 20;
    CHECK_FALSE(encodeDeclaredTypePayload(value));
    value.flags = 0;
    value.overrideIndex = 1u << 30;
    CHECK_FALSE(encodeDeclaredTypePayload(value));
}

TEST_CASE("Declared type graph validates targets cycles and cached resolution boundaries",
          "[slcu]") {
    auto record = [&](uint64_t id, uint64_t link, bool cached) {
        DeclaredTypePayload value;
        value.parent = localReference(ObjectId{1000});
        value.hasLink = link != 0;
        value.link = localReference(ObjectId{link});
        if (cached)
            value.type = {ReferenceTag::Builtin, RecordDomain::Object, 7};
        auto bytes = encodeDeclaredTypePayload(value, builtins);
        REQUIRE(bytes);
        return OwnedRecord{RecordKind::DeclaredType, id, std::move(*bytes)};
    };
    auto valid = [&](const std::vector<OwnedRecord>& records, uint64_t maxTypes = 100,
                     uint64_t maxDepth = 100) {
        std::vector<RecordInput> inputs;
        for (auto& item : records)
            inputs.push_back({item.kind, item.id, item.payload});
        auto bytes = writeRecordTables(inputs, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        return validateDeclaredTypeLinks(*view, builtins, maxTypes, maxDepth);
    };
    std::vector<OwnedRecord> records = {record(UINT64_MAX, 7, false), record(7, 42, false),
                                        record(42, 0, true)};
    CHECK(valid(records, 3, 3));
    CHECK_FALSE(valid(records, 2, 3));
    CHECK_FALSE(valid(records, 3, 2));
    CHECK_FALSE(valid(records, 3, 0));
    CHECK(valid({}, 0, 0));
    auto invalid = records;
    invalid.pop_back();
    CHECK_FALSE(valid(invalid));
    auto tree = encodeSyntaxTreePayload({SyntaxId{1}, {}, false});
    REQUIRE(tree);
    invalid.push_back({RecordKind::SyntaxTree, 42, *tree});
    CHECK_FALSE(valid(invalid));
    invalid = records;
    invalid.back() = record(42, UINT64_MAX, false);
    CHECK_FALSE(valid(invalid));
    // getType returns the cached type before looking at a retained link. Such a
    // boundary breaks the active dependency cycle without discarding its identity.
    invalid.back() = record(42, UINT64_MAX, true);
    CHECK(valid(invalid, 3, 3));
    CHECK_FALSE(valid(invalid, 3, 2));
    invalid.back() = record(42, 42, true);
    CHECK_FALSE(valid(invalid));
    invalid.back() = record(42, 999, true);
    CHECK_FALSE(valid(invalid)); // Dormant edges still require real local targets.

    records.clear();
    for (uint64_t i = 0; i < 4096; i++)
        records.push_back(record(i + 1, i, i == 0));
    // The target tail has already been visited when each longer path is checked.
    // Limits must count that tail, not only the current DFS path.
    CHECK(valid(records, 4096, 4096));
    CHECK_FALSE(valid(records, 4096, 4095));
}

TEST_CASE("Declared type owners validate mixed parameter and variable embedded identities",
          "[slcu]") {
    VariablePayload variable;
    variable.common.kind = *WireEnum<ast::SymbolKind>::encode(ast::SymbolKind::Variable);
    variable.common.name = StringId{1};
    variable.declaredType = ObjectId{5};
    variable.lifetime = *WireEnum<ast::VariableLifetime>::encode(ast::VariableLifetime::Static);
    variable.portBackrefs = {localReference(ObjectId{88})};
    ParameterSymbolPayload parameter;
    parameter.common.kind = *WireEnum<ast::SymbolKind>::encode(ast::SymbolKind::Parameter);
    parameter.common.name = StringId{1};
    parameter.common.attributes = {localReference(ObjectId{89})};
    parameter.declaredType = ObjectId{UINT64_MAX};
    DeclaredTypePayload type;
    type.parent = localReference(ObjectId{100});
    auto variableType = encodeDeclaredTypePayload(type);
    REQUIRE(variableType);
    type.parent = localReference(ObjectId{200});
    auto parameterType = encodeDeclaredTypePayload(type);
    REQUIRE(parameterType);
    auto variableBytes = encodeVariablePayload(variable);
    auto parameterBytes = encodeParameterSymbolPayload(parameter);
    REQUIRE(variableBytes);
    REQUIRE(parameterBytes);
    std::vector<OwnedRecord> records = {{RecordKind::Variable, 100, *variableBytes},
                                        {RecordKind::DeclaredType, 5, *variableType},
                                        {RecordKind::ParameterSymbol, 200, *parameterBytes},
                                        {RecordKind::DeclaredType, UINT64_MAX, *parameterType}};
    auto index = [&](const std::vector<OwnedRecord>& input, uint64_t maxOwners = 10,
                     uint64_t maxEntries = 10) {
        std::vector<RecordInput> refs;
        for (auto& record : input)
            refs.push_back({record.kind, record.id, record.payload});
        auto bytes = writeRecordTables(refs, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        auto result = indexDeclaredTypeOwners(*view, {}, maxOwners, maxEntries);
        if (result) {
            for (auto& group : *result) {
                CHECK(view->getRecords()[group.ownerRecord].id == group.owner.value);
                CHECK(view->getRecords()[group.declaredTypeRecord].id == group.declaredType.value);
            }
        }
        return result;
    };
    auto groups = index(records, 2, 2);
    REQUIRE(groups);
    REQUIRE(groups->size() == 2);
    CHECK((*groups)[0].owner == ObjectId{100});
    CHECK((*groups)[0].declaredType == ObjectId{5});
    CHECK((*groups)[1].owner == ObjectId{200});
    CHECK((*groups)[1].declaredType == ObjectId{UINT64_MAX});
    CHECK_FALSE(index(records, 1, 2));
    CHECK_FALSE(index(records, 2, 1));
    auto invalid = records;
    invalid.pop_back();
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid[3] = {RecordKind::ParameterSymbol, UINT64_MAX, *parameterBytes};
    CHECK_FALSE(index(invalid));
    invalid = records;
    type.parent = localReference(ObjectId{100});
    invalid[3].payload = *encodeDeclaredTypePayload(type);
    CHECK_FALSE(index(invalid));
    invalid = records;
    type.parent = localReference(ObjectId{200});
    invalid.push_back({RecordKind::DeclaredType, 201, *encodeDeclaredTypePayload(type)});
    CHECK_FALSE(index(invalid));
    invalid = records;
    parameter.declaredType = variable.declaredType;
    invalid[2].payload = *encodeParameterSymbolPayload(parameter);
    CHECK_FALSE(index(invalid));
    parameter.declaredType = ObjectId{UINT64_MAX};
    invalid = records;
    invalid.push_back({RecordKind::ParameterSymbol, 300, *encodeParameterSymbolPayload(parameter)});
    CHECK_FALSE(index(invalid));
    // Native owner kinds outside the supported index are not inferred from a
    // declared-type parent; their own codecs must validate their relationships.
    type.parent = localReference(ObjectId{999});
    records.push_back({RecordKind::DeclaredType, 202, *encodeDeclaredTypePayload(type)});
    CHECK(index(records));
}

TEST_CASE("Type parameter ownership validates the unique alias and retained declared type link",
          "[slcu]") {
    TypeParameterPayload parameter;
    parameter.common.kind = *WireEnum<ast::SymbolKind>::encode(ast::SymbolKind::TypeParameter);
    parameter.common.name = StringId{1};
    parameter.targetType = ObjectId{2};
    parameter.typeAlias = ObjectId{UINT64_MAX};
    parameter.restriction = *WireEnum<ast::ForwardTypeRestriction>::encode(
        ast::ForwardTypeRestriction::None);
    TypeAliasPayload alias;
    alias.common.kind = *WireEnum<ast::SymbolKind>::encode(ast::SymbolKind::TypeAlias);
    alias.common.name = StringId{1};
    alias.targetType = ObjectId{4};
    alias.visibility = *WireEnum<ast::Visibility>::encode(ast::Visibility::Public);
    DeclaredTypePayload target;
    target.parent = localReference(ObjectId{1});
    DeclaredTypePayload aliasTarget;
    aliasTarget.parent = localReference(parameter.typeAlias);
    aliasTarget.hasLink = true;
    aliasTarget.link = localReference(parameter.targetType);
    std::vector<OwnedRecord> records = {
        {RecordKind::TypeParameter, 1, *encodeTypeParameterPayload(parameter)},
        {RecordKind::DeclaredType, 2, *encodeDeclaredTypePayload(target)},
        {RecordKind::TypeAlias, UINT64_MAX, *encodeTypeAliasPayload(alias)},
        {RecordKind::DeclaredType, 4, *encodeDeclaredTypePayload(aliasTarget)}};
    auto index = [&](const std::vector<OwnedRecord>& input, uint64_t maxOwners = 10,
                     uint64_t maxEntries = 10) {
        std::vector<RecordInput> refs;
        for (auto& record : input)
            refs.push_back({record.kind, record.id, record.payload});
        auto bytes = writeRecordTables(refs, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        return indexDeclaredTypeOwners(*view, {}, maxOwners, maxEntries);
    };
    auto groups = index(records, 2, 0);
    REQUIRE(groups);
    REQUIRE(groups->size() == 2);
    CHECK((*groups)[0].owner == ObjectId{1});
    CHECK((*groups)[0].declaredType == ObjectId{2});
    CHECK((*groups)[1].owner == ObjectId{UINT64_MAX});
    CHECK((*groups)[1].declaredType == ObjectId{4});
    CHECK_FALSE(index(records, 1));
    auto reordered = records;
    std::ranges::reverse(reordered);
    CHECK(index(reordered));

    auto invalid = records;
    invalid.erase(invalid.begin() + 2);
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid[2] = {RecordKind::DeclaredType, UINT64_MAX, *encodeDeclaredTypePayload(target)};
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid.pop_back();
    CHECK_FALSE(index(invalid));
    invalid = records;
    aliasTarget.link = localReference(ObjectId{99});
    invalid[3].payload = *encodeDeclaredTypePayload(aliasTarget);
    CHECK_FALSE(index(invalid));
    aliasTarget.link = {ReferenceTag::External, RecordDomain::Object, 2};
    invalid[3].payload = *encodeDeclaredTypePayload(aliasTarget);
    CHECK_FALSE(index(invalid));
    aliasTarget.hasLink = false;
    aliasTarget.link = {};
    invalid[3].payload = *encodeDeclaredTypePayload(aliasTarget);
    CHECK_FALSE(index(invalid));

    // A cached type does not excuse a lost or redirected dormant link.
    aliasTarget.type = localReference(ObjectId{88});
    invalid[3].payload = *encodeDeclaredTypePayload(aliasTarget);
    CHECK_FALSE(index(invalid));
    aliasTarget.hasLink = true;
    aliasTarget.link = localReference(parameter.targetType);
    invalid[3].payload = *encodeDeclaredTypePayload(aliasTarget);
    CHECK(index(invalid));
    aliasTarget.parent = localReference(ObjectId{1});
    invalid[3].payload = *encodeDeclaredTypePayload(aliasTarget);
    CHECK_FALSE(index(invalid));

    invalid = records;
    parameter.targetType = ObjectId{6};
    target.parent = localReference(ObjectId{5});
    invalid.push_back({RecordKind::TypeParameter, 5, *encodeTypeParameterPayload(parameter)});
    invalid.push_back({RecordKind::DeclaredType, 6, *encodeDeclaredTypePayload(target)});
    CHECK_FALSE(index(invalid));
    parameter.targetType = ObjectId{2};
    parameter.common.attributes = {localReference(ObjectId{89})};
    invalid = records;
    invalid[0].payload = *encodeTypeParameterPayload(parameter);
    CHECK_FALSE(index(invalid, 2, 0));
    CHECK(index(invalid, 2, 1));
    alias.common.attributes = {localReference(ObjectId{90})};
    invalid[2].payload = *encodeTypeAliasPayload(alias);
    CHECK_FALSE(index(invalid, 2, 1));
    CHECK(index(invalid, 2, 2));
}
