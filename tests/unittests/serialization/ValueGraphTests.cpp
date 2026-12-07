// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ValueGraph.h"
#include "Test.h"

#include "slang/serialization/CompiledUnitFormat.h"

using namespace slang::serialization::detail;

namespace {
OwnedRecord constant(uint64_t id, ConstantKind kind, std::vector<ValueId> children = {},
                     StringId string = {}) {
    ConstantPayload value;
    value.kind = kind;
    value.children = std::move(children);
    value.string = string;
    auto payload = encodeConstantPayload(value);
    REQUIRE(payload);
    return {RecordKind::ConstantValue, id, std::move(*payload)};
}

std::vector<byte> imageOf(const std::vector<OwnedRecord>& records) {
    std::vector<RecordInput> inputs;
    for (auto& record : records)
        inputs.push_back({record.kind, record.id, record.payload});
    auto image = writeRecordTables(inputs, {});
    REQUIRE(image);
    return std::move(*image);
}
} // namespace

TEST_CASE("SLCU value graph resolves forward sparse IDs and owns expanded values", "[slcu]") {
    DecodedValueGraph graph;
    {
        std::vector<OwnedRecord> records;
        records.push_back(constant(20, ConstantKind::Elements,
                                   {ValueId{UINT64_MAX}, ValueId{7}, ValueId{UINT64_MAX}}));
        records.push_back(constant(7, ConstantKind::String, {}, StringId{900}));
        records.push_back({RecordKind::IntegerValue, UINT64_MAX,
                           slang::serialization::encodeInteger(SVInt::fromString("257'hxz123"))});
        records.push_back({RecordKind::StringBytes, 900, encodeString(std::string("a\0b", 3))});
        auto image = imageOf(records);
        auto view = RecordTableView::read(image);
        REQUIRE(view);
        auto decoded = decodeValueGraph(*view);
        REQUIRE(decoded);
        graph = std::move(*decoded);
    }
    auto value = graph.find(ValueId{20});
    REQUIRE(value);
    REQUIRE(value->isUnpacked());
    REQUIRE(value->elements().size() == 3);
    CHECK(exactlyEqual(value->elements()[0].integer(), SVInt::fromString("257'hxz123")));
    CHECK(value->elements()[1].str() == std::string("a\0b", 3));
    CHECK(exactlyEqual(value->elements()[0].integer(), value->elements()[2].integer()));
    CHECK(graph.find(ValueId{UINT64_MAX})->integer().getBitWidth() == 257);
    CHECK(graph.find(ValueId{7})->str() == std::string("a\0b", 3));
    CHECK(graph.find(ValueId{1}) == nullptr);
    CHECK(graph.find(ValueId{}) == nullptr);
}

TEST_CASE("SLCU value graph rejects missing links cycles depth and expanded copies", "[slcu]") {
    auto check = [](const std::vector<OwnedRecord>& records, const ValueGraphLimits& limits,
                    std::string_view reason) {
        auto image = imageOf(records);
        auto view = RecordTableView::read(image);
        REQUIRE(view);
        auto graph = decodeValueGraph(*view, limits);
        REQUIRE_FALSE(graph);
        CHECK(graph.error().find(reason) != std::string::npos);
    };
    check({constant(1, ConstantKind::Elements, {ValueId{2}})}, {}, "missing");
    check({constant(1, ConstantKind::String, {}, StringId{2})}, {}, "missing");
    check({constant(1, ConstantKind::Elements, {ValueId{1}})}, {}, "cyclic");
    check({constant(1, ConstantKind::Invalid), constant(2, ConstantKind::Elements, {ValueId{3}}),
           constant(3, ConstantKind::Union, {ValueId{2}})},
          {}, "cyclic");
    std::vector<OwnedRecord> dag;
    dag.push_back(constant(1, ConstantKind::Invalid));
    for (uint64_t id = 2; id <= 24; id++)
        dag.push_back(constant(id, ConstantKind::Elements, {ValueId{id - 1}, ValueId{id - 1}}));
    ValueGraphLimits limits;
    limits.maxExpandedValues = 1000;
    check(dag, limits, "expansion");
    limits = {};
    limits.maxDepth = 3;
    check(dag, limits, "depth");
    limits = {};
    limits.maxEdges = 3;
    check(dag, limits, "limit");
    limits = {};
    limits.maxValues = 2;
    check(dag, limits, "descriptor");
    limits = {};
    limits.maxBytes = 1;
    check(dag, limits, "descriptor");
    limits = {};
    limits.maxIntegerBits = 8;
    check({{RecordKind::IntegerValue, 1, slang::serialization::encodeInteger(SVInt(32, 1, false))}},
          limits, "width");
    limits = {};
    limits.maxExpandedValues = 1;
    check({constant(1, ConstantKind::Invalid), constant(2, ConstantKind::Null)}, limits, "total");
}

TEST_CASE("SLCU value graph applies aggregate string copy and depth budgets", "[slcu]") {
    std::vector<OwnedRecord> records;
    records.push_back({RecordKind::StringBytes, 1, encodeString(std::string(4096, 'x'))});
    records.push_back(constant(1, ConstantKind::String, {}, StringId{1}));
    for (uint64_t id = 2; id <= 8; id++)
        records.push_back(constant(id, ConstantKind::Elements, {ValueId{1}, ValueId{1}}));
    auto image = imageOf(records);
    auto view = RecordTableView::read(image);
    REQUIRE(view);
    ValueGraphLimits limits;
    limits.maxBytes = 20000;
    CHECK_FALSE(decodeValueGraph(*view, limits));
    limits.maxBytes = 100000;
    CHECK(decodeValueGraph(*view, limits));
    limits.maxDepth = 1;
    CHECK_FALSE(decodeValueGraph(*view, limits));
    auto empty = imageOf({});
    auto emptyView = RecordTableView::read(empty);
    REQUIRE(emptyView);
    limits.maxBytes = 0;
    limits.maxValues = 0;
    limits.maxEdges = 0;
    limits.maxExpandedValues = 0;
    limits.maxDepth = 0;
    auto decoded = decodeValueGraph(*emptyView, limits);
    REQUIRE(decoded);
    CHECK(decoded->values.empty());
}
