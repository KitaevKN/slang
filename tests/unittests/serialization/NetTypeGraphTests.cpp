// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeRecords.h"
#include "../../../source/serialization/NetTypeGraph.h"
#include "../../../source/serialization/NetTypeRecords.h"
#include "../../../source/serialization/SourceGraphCodec.h"
#include "SlcuWireEnums.h"
#include <catch2/catch_test_macros.hpp>

using namespace slang;
using namespace slang::serialization::detail;

TEST_CASE("Cached net type alias graphs reject malformed local edges and cycles", "[slcu]") {
    NetTypePayload value;
    value.common.kind = *WireEnum<ast::SymbolKind>::encode(ast::SymbolKind::NetType);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{90})};
    value.declaredType = ObjectId{99};
    value.aliasInitialized = true;
    std::vector<OwnedRecord> records = {{RecordKind::NetType, 1, *encodeNetTypePayload(value)}};
    value.aliasTarget = localReference(ObjectId{1});
    records.push_back({RecordKind::NetType, UINT64_MAX, *encodeNetTypePayload(value)});
    auto validate = [&](const std::vector<OwnedRecord>& input, uint64_t nodes = 10,
                        uint64_t attributes = 10, uint64_t depth = 10) {
        std::vector<RecordInput> refs;
        for (auto& record : input)
            refs.push_back({record.kind, record.id, record.payload});
        auto bytes = writeRecordTables(refs, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        return validateNetTypeAliases(*view, {}, nodes, attributes, depth);
    };
    CHECK(validate(records, 2, 2, 2));
    CHECK_FALSE(validate(records, 1, 2, 2));
    CHECK_FALSE(validate(records, 2, 1, 2));
    CHECK_FALSE(validate(records, 2, 2, 1));
    auto invalid = records;
    invalid.erase(invalid.begin());
    CHECK_FALSE(validate(invalid));
    DeclaredTypePayload declared;
    declared.parent = localReference(ObjectId{7});
    invalid.push_back({RecordKind::DeclaredType, 1, *encodeDeclaredTypePayload(declared)});
    CHECK_FALSE(validate(invalid));
    invalid = records;
    invalid.front().payload = *encodeNetTypePayload(value);
    CHECK_FALSE(validate(invalid));
    value.aliasTarget = localReference(ObjectId{UINT64_MAX});
    invalid.front().payload = *encodeNetTypePayload(value);
    CHECK_FALSE(validate(invalid));
    value.aliasTarget = {ReferenceTag::External, RecordDomain::Object, 1};
    invalid.front().payload = *encodeNetTypePayload(value);
    CHECK(validate(invalid));
    value.aliasTarget = {};
    value.aliasInitialized = false;
    // Pending alias syntax is deliberately not inspected or semantically resolved.
    invalid.front().payload = *encodeNetTypePayload(value);
    CHECK(validate(invalid));
    CHECK(validate({}, 0, 0, 0));
    records.clear();
    value.common.attributes.clear();
    value.aliasInitialized = true;
    for (uint64_t id = 1; id <= 4096; id++) {
        records.push_back({RecordKind::NetType, id, *encodeNetTypePayload(value)});
        value.aliasTarget = localReference(ObjectId{id});
    }
    CHECK(validate(records, 4096, 0, 4096));
    CHECK_FALSE(validate(records, 4096, 0, 4095));
    records.front().payload = *encodeNetTypePayload(value);
    CHECK_FALSE(validate(records, 4096, 0, 4096));
}
