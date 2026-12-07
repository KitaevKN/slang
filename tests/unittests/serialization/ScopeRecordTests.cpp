// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitRecords.h"
#include "../../../source/serialization/DefinitionRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/ScopeRecords.h"
#include "../../../source/serialization/SourceGraphCodec.h"
#include "../../../source/serialization/TypeAliasRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

namespace {
Reference local(uint64_t id) {
    return {ReferenceTag::Local, RecordDomain::Object, id};
}
ScopePayload scopeState() {
    ScopePayload value;
    value.owner = local(10);
    value.flags = 63;
    value.members = {{local(1), 0}, {local(UINT64_MAX), 9}};
    value.names = {{StringId{1}, local(1)}, {StringId{2}, local(UINT64_MAX)}};
    value.imports = {local(3)};
    value.importedNames = {{StringId{3}, {ReferenceTag::External, RecordDomain::Object, 7}}};
    return value;
}
} // namespace

TEST_CASE("Scope wire state retains declaration order maps and import flags", "[slcu]") {
    auto value = scopeState();
    auto bytes = encodeScopePayload(value);
    REQUIRE(bytes);
    auto decoded = decodeScopePayload(*bytes, {}, 6);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    CHECK_FALSE(decodeScopePayload(*bytes, {}, 5));
    value.members[0].index = 9;
    bytes = encodeScopePayload(value);
    REQUIRE(bytes);
    decoded = decodeScopePayload(*bytes);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    value.owner = {ReferenceTag::Builtin, RecordDomain::Object, 77};
    BuiltinReference builtins[] = {{RecordDomain::Object, 77}};
    CHECK_FALSE(encodeScopePayload(value));
    bytes = encodeScopePayload(value, builtins);
    REQUIRE(bytes);
    CHECK(validateScopePayload(*bytes));
    CHECK_FALSE(decodeScopePayload(*bytes));
    REQUIRE(decodeScopePayload(*bytes, builtins));
}

TEST_CASE("Scope service records use owner references instead of duplicate ObjectIDs", "[slcu]") {
    auto bytes = encodeScopePayload(scopeState());
    REQUIRE(bytes);
    RecordInput input{RecordKind::ScopeState, 0, *bytes};
    auto image = writeRecordTables(std::span(&input, 1), {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    REQUIRE(view->getRecords().size() == 1);
    auto record = view->getRecords()[0];
    CHECK(record.section == 11);
    CHECK(record.domain == RecordDomain::None);
    CHECK(record.id == 0);
    auto decoded = decodeScopePayload(view->getPayload(0));
    REQUIRE(decoded);
    CHECK(*decoded == scopeState());
    input.id = 10;
    CHECK_FALSE(writeRecordTables(std::span(&input, 1), {}));
}

TEST_CASE("Scope records reject invalid flags ownership order and truncated collections",
          "[slcu]") {
    auto value = scopeState();
    auto bytes = encodeScopePayload(value);
    REQUIRE(bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateScopePayload(std::span(*bytes).first(size)));
    for (size_t offset : {size_t(0), size_t(1), size_t(2), size_t(16), size_t(20), size_t(32),
                          size_t(34), size_t(48), size_t(52)}) {
        auto invalid = *bytes;
        invalid[offset] = byte{0xff};
        CHECK_FALSE(validateScopePayload(invalid));
    }
    auto invalid = *bytes;
    invalid.push_back(byte{0});
    CHECK_FALSE(validateScopePayload(invalid));
    value.flags = 32;
    CHECK_FALSE(encodeScopePayload(value));
    value.flags = 0;
    CHECK_FALSE(encodeScopePayload(value));
    value.flags = 63;
    value.members[1].symbol.tag = ReferenceTag::External;
    CHECK_FALSE(encodeScopePayload(value));
    value = scopeState();
    value.members[0].index = 10;
    CHECK_FALSE(encodeScopePayload(value));
    value = scopeState();
    value.owner.tag = ReferenceTag::External;
    CHECK_FALSE(encodeScopePayload(value));
    value = scopeState();
    value.names[0].name = {};
    CHECK_FALSE(encodeScopePayload(value));
    ScopePayload empty;
    empty.owner = local(1);
    bytes = encodeScopePayload(empty);
    REQUIRE(bytes);
    CHECK(bytes->size() == 56);
    REQUIRE(decodeScopePayload(*bytes, {}, 0));
}

TEST_CASE("Symbol scope records preserve all parent reference forms and exact indices", "[slcu]") {
    const BuiltinReference builtin{RecordDomain::Object, 7};
    const Reference parents[] = {{},
                                 local(2),
                                 {ReferenceTag::Builtin, RecordDomain::Object, 7},
                                 {ReferenceTag::External, RecordDomain::Object, 7}};
    for (auto parent : parents) {
        SymbolScopePayload value{ObjectId{1}, parent, UINT32_MAX};
        auto bytes = encodeSymbolScopePayload(value, std::span(&builtin, 1));
        REQUIRE(bytes);
        REQUIRE(bytes->size() == 32);
        CHECK(validateSymbolScopePayload(*bytes));
        auto decoded = decodeSymbolScopePayload(*bytes, std::span(&builtin, 1));
        REQUIRE(decoded);
        CHECK(*decoded == value);
        if (parent.tag == ReferenceTag::Builtin)
            CHECK_FALSE(decodeSymbolScopePayload(*bytes));
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateSymbolScopePayload(std::span(*bytes).first(size)));
        auto invalid = *bytes;
        invalid.back() = byte{1};
        CHECK_FALSE(validateSymbolScopePayload(invalid));
        invalid = *bytes;
        invalid.push_back(byte{0});
        CHECK_FALSE(validateSymbolScopePayload(invalid));
        RecordInput record{RecordKind::SymbolScope, 0, *bytes};
        auto image = writeRecordTables(std::span(&record, 1), {});
        REQUIRE(image);
        auto table = RecordTableView::read(*image);
        REQUIRE(table);
        REQUIRE(table->getRecords().size() == 1);
        CHECK(table->getRecords()[0].domain == RecordDomain::None);
        CHECK(table->getRecords()[0].id == 0);
        CHECK(decodeSymbolScopePayload(table->getPayload(0), std::span(&builtin, 1)));
    }
    CHECK_FALSE(encodeSymbolScopePayload({{}, {}, 0}));
    CHECK_FALSE(encodeSymbolScopePayload({ObjectId{1}, local(1), 0}));
    CHECK_FALSE(
        encodeSymbolScopePayload({ObjectId{1}, {ReferenceTag::Local, RecordDomain::Syntax, 2}, 0}));
}

TEST_CASE("Symbol attachment index validates local coverage membership and ancestry", "[slcu]") {
    CompilationUnitPayload unit;
    unit.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::CompilationUnit);
    unit.common.name = StringId{1};
    unit.library = localReference(LibraryId{1});
    auto unitBytes = encodeCompilationUnitPayload(unit);
    REQUIRE(unitBytes);
    TypeAliasPayload alias;
    alias.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TypeAlias);
    alias.common.name = StringId{1};
    alias.targetType = ObjectId{77};
    alias.visibility = *WireEnum<Visibility>::encode(Visibility::Public);
    auto aliasBytes = encodeTypeAliasPayload(alias);
    REQUIRE(aliasBytes);
    ScopePayload scope;
    scope.owner = local(1);
    scope.members = {{local(2), 5}};
    auto attachment = [&](uint64_t owner, Reference parent, uint32_t index) {
        auto bytes = encodeSymbolScopePayload({ObjectId{owner}, parent, index});
        REQUIRE(bytes);
        return OwnedRecord{RecordKind::SymbolScope, 0, *bytes};
    };
    std::vector<OwnedRecord> records = {{RecordKind::CompilationUnit, 1, *unitBytes},
                                        {RecordKind::TypeAlias, 2, *aliasBytes},
                                        {RecordKind::TypeAlias, UINT64_MAX, *aliasBytes},
                                        attachment(1, {}, 0),
                                        attachment(2, local(1), 5),
                                        attachment(UINT64_MAX, local(1), 0),
                                        {RecordKind::ScopeState, 0, *encodeScopePayload(scope)}};
    auto index = [&](const std::vector<OwnedRecord>& input, uint64_t maxSymbols = 10,
                     uint64_t maxEntries = 10, uint64_t maxDepth = 10) {
        std::vector<RecordInput> refs;
        for (auto& record : input)
            refs.push_back({record.kind, record.id, record.payload});
        auto bytes = writeRecordTables(refs, {});
        REQUIRE(bytes);
        auto table = RecordTableView::read(*bytes);
        REQUIRE(table);
        auto result = indexSymbolScopes(*table, {}, maxSymbols, maxEntries, maxDepth);
        if (result) {
            for (auto& group : *result) {
                CHECK(table->getRecords()[group.symbolRecord].id == group.owner.value);
                CHECK(table->getRecords()[group.attachmentRecord].kind ==
                      uint32_t(RecordKind::SymbolScope));
                CHECK(group.state.owner == group.owner);
            }
        }
        return result;
    };
    CHECK(isSymbolRecordKind(RecordKind::TypeAlias));
    CHECK_FALSE(isScopeRecordKind(RecordKind::TypeAlias));
    CHECK(isScopeRecordKind(RecordKind::CompilationUnit));
    CHECK_FALSE(isSymbolRecordKind(RecordKind::DeclaredType));
    auto groups = index(records, 3, 2, 2);
    REQUIRE(groups);
    CHECK(groups->size() == 3);
    CHECK_FALSE(index(records, 2));
    CHECK_FALSE(index(records, 3, 1));
    CHECK_FALSE(index(records, 3, 2, 1));
    auto invalid = records;
    invalid.erase(invalid.begin() + 5);
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid.push_back(records[5]);
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid[5] = attachment(99, local(1), 0);
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid[5] = attachment(UINT64_MAX, local(2), 0);
    CHECK_FALSE(index(invalid));
    invalid[5] = attachment(UINT64_MAX, local(99), 0);
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid[4] = attachment(2, local(1), 4);
    CHECK_FALSE(index(invalid));
    invalid[4] = attachment(2, {}, 5);
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid.pop_back();
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid.push_back(records.back());
    CHECK_FALSE(index(invalid));
    invalid = records;
    scope.owner = local(2);
    invalid.back().payload = *encodeScopePayload(scope);
    CHECK_FALSE(index(invalid));
    scope.owner = local(1);
    scope.members.push_back({local(99), 6});
    invalid = records;
    invalid.back().payload = *encodeScopePayload(scope);
    CHECK_FALSE(index(invalid));
    scope.members.back() = {local(2), 5};
    invalid.back().payload = *encodeScopePayload(scope);
    CHECK_FALSE(index(invalid));

    DefinitionPayload definition;
    definition.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Definition);
    definition.common.name = StringId{1};
    definition.parent = local(1);
    definition.index = 5;
    definition.defaultNetType = local(99);
    definition.library = localReference(LibraryId{1});
    definition.kind = *WireEnum<DefinitionKind>::encode(DefinitionKind::Module);
    definition.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Static);
    definition.unconnectedDrive = *WireEnum<UnconnectedDrive>::encode(UnconnectedDrive::None);
    auto withDefinition = records;
    withDefinition[1] = {RecordKind::Definition, 2, *encodeDefinitionPayload(definition)};
    CHECK(index(withDefinition));
    definition.index = 6;
    withDefinition[1].payload = *encodeDefinitionPayload(definition);
    CHECK_FALSE(index(withDefinition));
    definition.index = 5;
    definition.parent = local(99);
    withDefinition[1].payload = *encodeDefinitionPayload(definition);
    CHECK_FALSE(index(withDefinition));

    // Scopes need not be members of their parent, but their attachment graph
    // must still be acyclic. A cached ancestor tail contributes to the depth bound.
    std::vector<OwnedRecord> chain;
    for (uint64_t id = 1; id <= 4; id++) {
        ScopePayload empty;
        empty.owner = local(id);
        chain.push_back({RecordKind::CompilationUnit, id, *unitBytes});
        chain.push_back(attachment(id, id == 1 ? Reference{} : local(id - 1), 0));
        chain.push_back({RecordKind::ScopeState, 0, *encodeScopePayload(empty)});
    }
    CHECK(index(chain, 4, 4, 4));
    CHECK_FALSE(index(chain, 4, 4, 3));
    chain[1] = attachment(1, local(4), 0);
    CHECK_FALSE(index(chain));
}
