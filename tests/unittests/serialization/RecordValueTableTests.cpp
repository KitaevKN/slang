// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/RecordValueTable.h"
#include "Test.h"
#include <bit>

#include "slang/serialization/CompiledUnitFormat.h"

using namespace slang::serialization::detail;

TEST_CASE("SLCU value writer reuses token integers strings and composite values", "[slcu]") {
    std::vector<OwnedRecord> records;
    auto integer = SVInt::fromString("129'sh123xz");
    records.push_back(
        {RecordKind::IntegerValue, UINT64_MAX, slang::serialization::encodeInteger(integer)});
    records.push_back({RecordKind::StringBytes, 7, encodeString("text")});
    auto strings = RecordStringTable::create(records, 100, 10000);
    auto table = RecordValueTable::create(records);
    REQUIRE(strings);
    REQUIRE(table);
    ValueId root;
    {
        ConstantValue::Elements elements;
        elements.emplace_back(integer);
        elements.emplace_back(std::string("text"));
        elements.emplace_back(integer);
        elements.emplace_back(std::string("text"));
        ConstantValue value(std::move(elements));
        auto id = table->intern(value, *strings, records);
        REQUIRE(id);
        root = *id;
        REQUIRE(records.size() == 4); // one new string value and one array
        auto again = table->intern(value, *strings, records);
        REQUIRE(again);
        CHECK(*again == root);
        CHECK(records.size() == 4);
        ConstantValue sameInteger(integer);
        auto existing = table->intern(sameInteger, *strings, records);
        REQUIRE(existing);
        CHECK(existing->value == UINT64_MAX);
    }
    std::vector<RecordInput> inputs;
    for (auto& record : records)
        inputs.push_back({record.kind, record.id, record.payload});
    auto image = writeRecordTables(inputs, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    auto decoded = decodeValueGraph(*view);
    REQUIRE(decoded);
    auto value = decoded->find(root);
    REQUIRE(value);
    REQUIRE(value->elements().size() == 4);
    CHECK(exactlyEqual(value->elements()[0].integer(), integer));
    CHECK(value->elements()[1].str() == "text");
    CHECK(exactlyEqual(value->elements()[2].integer(), integer));
    CHECK(value->elements()[3].str() == "text");
}

TEST_CASE("SLCU value interning preserves bitwise and variant distinctions", "[slcu]") {
    std::vector<OwnedRecord> records;
    auto strings = RecordStringTable::create(records, 100, 10000);
    auto table = RecordValueTable::create(records);
    REQUIRE(strings);
    REQUIRE(table);
    std::vector<ConstantValue> values;
    values.emplace_back();
    values.emplace_back(ConstantValue::NullPlaceholder{});
    values.emplace_back(ConstantValue::UnboundedPlaceholder{});
    values.emplace_back(real_t(0.0));
    values.emplace_back(real_t(-0.0));
    values.emplace_back(shortreal_t(0.0f));
    values.emplace_back(real_t(std::bit_cast<double>(uint64_t(0x7ff812345678abcd))));
    values.emplace_back(real_t(std::bit_cast<double>(uint64_t(0x7ff812345678abce))));
    values.emplace_back(SVInt(32, 1, true));
    values.emplace_back(SVInt(32, 1, false));
    values.emplace_back(SVInt(64, 1, false));
    flat_hash_set<uint64_t> ids;
    for (auto& value : values) {
        auto id = table->intern(value, *strings, records);
        REQUIRE(id);
        CHECK(ids.insert(id->value).second);
        auto same = table->intern(value, *strings, records);
        REQUIRE(same);
        CHECK(*same == *id);
    }
    CHECK(records.size() == values.size());
}

TEST_CASE("SLCU value writer bounds traversal and rejects malformed seeds", "[slcu]") {
    std::vector<OwnedRecord> records;
    auto strings = RecordStringTable::create(records, 100, 10000);
    REQUIRE(strings);
    ValueGraphLimits limits;
    limits.maxDepth = 1;
    auto table = RecordValueTable::create(records, limits);
    REQUIRE(table);
    ConstantValue array(ConstantValue::Elements{ConstantValue(SVInt(32, 1, false))});
    CHECK_FALSE(table->intern(array, *strings, records));
    CHECK(records.empty());
    limits = {};
    limits.maxEdges = 0;
    table = RecordValueTable::create(records, limits);
    REQUIRE(table);
    CHECK_FALSE(table->intern(array, *strings, records));
    limits = {};
    limits.maxExpandedValues = 0;
    table = RecordValueTable::create(records, limits);
    REQUIRE(table);
    CHECK_FALSE(table->intern(array, *strings, records));
    limits = {};
    limits.maxBytes = 1;
    table = RecordValueTable::create(records, limits);
    REQUIRE(table);
    CHECK_FALSE(table->intern(array, *strings, records));
    limits = {};
    limits.maxIntegerBits = 8;
    table = RecordValueTable::create(records, limits);
    REQUIRE(table);
    CHECK_FALSE(table->intern(array, *strings, records));
    records.push_back(
        {RecordKind::IntegerValue, 1, slang::serialization::encodeInteger(SVInt(32, 1, false))});
    CHECK_FALSE(RecordValueTable::create(records, limits));
    records.push_back(records.front());
    CHECK_FALSE(RecordValueTable::create(records));
    records.resize(1);
    records[0].payload.pop_back();
    CHECK_FALSE(RecordValueTable::create(records));
}
