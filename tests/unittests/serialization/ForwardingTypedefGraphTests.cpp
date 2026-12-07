// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ForwardingTypedefGraph.h"
#include "../../../source/serialization/ForwardingTypedefRecords.h"
#include "../../../source/serialization/SourceGraphCodec.h"
#include "../../../source/serialization/TypeAliasRecords.h"
#include "SlcuWireEnums.h"
#include <catch2/catch_test_macros.hpp>

using namespace slang;
using namespace slang::serialization::detail;

TEST_CASE("Forward typedef graph validates heads successors cycles and resource budgets",
          "[slcu]") {
    ForwardingTypedefPayload forward;
    forward.common.kind = *WireEnum<ast::SymbolKind>::encode(ast::SymbolKind::ForwardingTypedef);
    forward.common.name = StringId{1};
    forward.restriction = *WireEnum<ast::ForwardTypeRestriction>::encode(
        ast::ForwardTypeRestriction::None);
    forward.common.attributes = {localReference(ObjectId{90})};
    TypeAliasPayload alias;
    alias.common.kind = *WireEnum<ast::SymbolKind>::encode(ast::SymbolKind::TypeAlias);
    alias.common.name = StringId{1};
    alias.targetType = ObjectId{99};
    alias.visibility = *WireEnum<ast::Visibility>::encode(ast::Visibility::Public);
    alias.firstForward = localReference(ObjectId{UINT64_MAX});
    std::vector<OwnedRecord> records = {{RecordKind::TypeAlias, 1, *encodeTypeAliasPayload(alias)},
                                        {RecordKind::ForwardingTypedef, 2,
                                         *encodeForwardingTypedefPayload(forward)}};
    forward.next = localReference(ObjectId{2});
    records.push_back(
        {RecordKind::ForwardingTypedef, UINT64_MAX, *encodeForwardingTypedefPayload(forward)});
    auto validate = [&](const std::vector<OwnedRecord>& input, uint64_t maxNodes = 10,
                        uint64_t maxEntries = 10, uint64_t maxDepth = 10) {
        std::vector<RecordInput> refs;
        for (auto& record : input)
            refs.push_back({record.kind, record.id, record.payload});
        auto bytes = writeRecordTables(refs, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        return validateForwardingTypedefLinks(*view, {}, maxNodes, maxEntries, maxDepth);
    };
    CHECK(validate(records, 3, 2, 2));
    CHECK_FALSE(validate(records, 2, 2, 2));
    CHECK_FALSE(validate(records, 3, 1, 2));
    CHECK_FALSE(validate(records, 3, 2, 1));
    auto invalid = records;
    invalid.pop_back();
    CHECK_FALSE(validate(invalid));
    invalid = records;
    alias.firstForward = localReference(ObjectId{1});
    invalid[0].payload = *encodeTypeAliasPayload(alias);
    CHECK_FALSE(validate(invalid));
    invalid = records;
    forward.next = localReference(ObjectId{1});
    invalid[2].payload = *encodeForwardingTypedefPayload(forward);
    CHECK_FALSE(validate(invalid));
    forward.next = localReference(ObjectId{999});
    invalid[2].payload = *encodeForwardingTypedefPayload(forward);
    CHECK_FALSE(validate(invalid));
    forward.next = localReference(ObjectId{UINT64_MAX});
    invalid[2].payload = *encodeForwardingTypedefPayload(forward);
    CHECK_FALSE(validate(invalid));
    invalid = records;
    invalid[1].payload = *encodeForwardingTypedefPayload(forward);
    CHECK_FALSE(validate(invalid));
    forward.next = {ReferenceTag::External, RecordDomain::Object, 1};
    invalid[1].payload = *encodeForwardingTypedefPayload(forward);
    CHECK(validate(invalid));
    alias.firstForward = {ReferenceTag::External, RecordDomain::Object, 1};
    invalid[0].payload = *encodeTypeAliasPayload(alias);
    CHECK(validate(invalid));
    CHECK(validate({}, 0, 0, 0));

    records.clear();
    forward.common.attributes.clear();
    forward.next = {};
    for (uint64_t id = 1; id <= 4096; id++) {
        records.push_back(
            {RecordKind::ForwardingTypedef, id, *encodeForwardingTypedefPayload(forward)});
        forward.next = localReference(ObjectId{id});
    }
    // Leaf-first visitation must count already validated tails in the depth bound.
    CHECK(validate(records, 4096, 0, 4096));
    CHECK_FALSE(validate(records, 4096, 0, 4095));
    records.front().payload = *encodeForwardingTypedefPayload(forward);
    CHECK_FALSE(validate(records, 4096, 0, 4096));
}
