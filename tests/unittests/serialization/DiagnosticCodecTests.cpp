// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DiagnosticRecords.h"
#include "../../../source/serialization/RecordStringTable.h"
#include "Test.h"

#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("SLCU diagnostics preserve structured arguments and rebind native types", "[slcu]") {
    const std::array builtins{BuiltinReference{RecordDomain::Object, 1}};
    const Reference builtin{ReferenceTag::Builtin, RecordDomain::Object, 1};
    auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
        return LocationId{1};
    };
    auto symbol = [&](const ast::Symbol&) -> nonstd::expected<Reference, std::string> {
        return builtin;
    };
    auto type = [&](const ast::Type&) -> nonstd::expected<Reference, std::string> {
        return builtin;
    };
    std::vector<ConstantValue> values;
    auto value = [&](const ConstantValue& input) -> nonstd::expected<ValueId, std::string> {
        values.push_back(input);
        return ValueId{values.size()};
    };
    DiagnosticCaptureContext capture{location, symbol, type, value, builtins};
    DiagnosticGraph graph;
    auto code = DiagCode::KnownCodes.front();
    {
        Diagnostic invalid(code, SourceLocation{});
        invalid.args.emplace_back(Diagnostic::CustomArgType{SLANG_TYPEOF(int), 42});
        CHECK_FALSE(captureDiagnostics(std::span(&invalid, 1), capture));
        invalid.args.clear();
        invalid.code = DiagCode(DiagSubsystem::Invalid, UINT16_MAX);
        CHECK_FALSE(captureDiagnostics(std::span(&invalid, 1), capture));
        invalid.code = code;
        invalid.args.emplace_back(std::string(100, 'x'));
        DiagnosticLimits limits;
        limits.maxTextBytes = 1;
        CHECK_FALSE(captureDiagnostics(std::span(&invalid, 1), capture, limits));
    }
    {
        ast::Compilation producer;
        Diagnostic input(producer.getIntType(), code, SourceLocation::NoLocation);
        input.args = {std::string("a\0b", 3),
                      INT64_MIN,
                      UINT64_MAX,
                      char(255),
                      ConstantValue(SVInt::fromString("129'h123456789abcdef0123456789")),
                      Diagnostic::CustomArgType{SLANG_TYPEOF(const ast::Type*),
                                                &producer.getIntType()}};
        input.ranges.emplace_back(SourceLocation{}, SourceLocation::NoLocation);
        input.coalesceCount = 0;
        input.notes.emplace_back(code, SourceLocation{});
        input.notes.back().notes.emplace_back(code, SourceLocation::NoLocation);
        auto saved = captureDiagnostics(std::span(&input, 1), capture);
        REQUIRE(saved);
        graph = std::move(*saved);
    }
    std::vector<std::string> strings;
    auto intern = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
        strings.emplace_back(text);
        return StringId{strings.size()};
    };
    auto resolve = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (!id.value || id.value > strings.size())
            return nonstd::make_unexpected("missing string"s);
        return strings[size_t(id.value - 1)];
    };
    auto bytes = encodeDiagnostics(graph, intern, builtins);
    REQUIRE(bytes);
    REQUIRE(validateDiagnosticPayload(*bytes));
    CHECK_FALSE(decodeDiagnostics(*bytes, resolve, {}));
    auto decoded = decodeDiagnostics(*bytes, resolve, builtins);
    REQUIRE(decoded);
    graph = std::move(*decoded);
    strings.clear();
    bytes->clear();
    ast::Compilation consumer;
    size_t calls = 0;
    auto restoreLocation = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        calls++;
        REQUIRE(id.value == 1);
        return SourceLocation::NoLocation;
    };
    auto restoreSymbol =
        [&](const Reference& ref) -> nonstd::expected<const ast::Symbol*, std::string> {
        calls++;
        REQUIRE(ref == builtin);
        return &consumer.getIntType();
    };
    auto restoreType =
        [&](const Reference& ref) -> nonstd::expected<const ast::Type*, std::string> {
        calls++;
        REQUIRE(ref == builtin);
        return &consumer.getIntType();
    };
    auto restoreValue = [&](ValueId id) -> nonstd::expected<ConstantValue, std::string> {
        calls++;
        REQUIRE(id.value == 1);
        return values.at(size_t(id.value - 1));
    };
    DiagnosticRestoreContext restore{restoreLocation, restoreSymbol, restoreType, restoreValue,
                                     builtins};
    auto result = restoreDiagnostics(graph, restore);
    REQUIRE(result);
    REQUIRE(result->size() == 1);
    auto& diagnostic = result->front();
    CHECK(diagnostic.code == code);
    CHECK(diagnostic.location == SourceLocation::NoLocation);
    CHECK(diagnostic.symbol == &consumer.getIntType());
    REQUIRE(diagnostic.args.size() == 6);
    CHECK(std::get<std::string>(diagnostic.args[0]) == std::string("a\0b", 3));
    CHECK(std::get<int64_t>(diagnostic.args[1]) == INT64_MIN);
    CHECK(std::get<uint64_t>(diagnostic.args[2]) == UINT64_MAX);
    CHECK(std::get<char>(diagnostic.args[3]) == char(255));
    CHECK(std::get<ConstantValue>(diagnostic.args[4]) == values.front());
    CHECK(std::any_cast<const ast::Type*>(
              std::get<Diagnostic::CustomArgType>(diagnostic.args[5]).second) ==
          &consumer.getIntType());
    REQUIRE(diagnostic.ranges.size() == 1);
    CHECK(diagnostic.ranges[0].start() == SourceLocation{});
    CHECK(diagnostic.ranges[0].end() == SourceLocation::NoLocation);
    REQUIRE(diagnostic.coalesceCount);
    CHECK(*diagnostic.coalesceCount == 0);
    REQUIRE(diagnostic.notes.size() == 1);
    CHECK(diagnostic.notes[0].symbol == nullptr);
    REQUIRE(diagnostic.notes[0].notes.size() == 1);
    CHECK(diagnostic.notes[0].notes[0].location == SourceLocation::NoLocation);
    auto missingType = [](const Reference&) -> nonstd::expected<const ast::Type*, std::string> {
        return nullptr;
    };
    DiagnosticRestoreContext missing{restoreLocation, restoreSymbol, missingType, restoreValue,
                                     builtins};
    CHECK_FALSE(restoreDiagnostics(graph, missing));
    calls = 0;
    graph.nodes[0].notes.push_back(graph.nodes[0].notes.front());
    CHECK_FALSE(restoreDiagnostics(graph, restore));
    CHECK(calls == 0);
}

TEST_CASE("SLCU diagnostic validation rejects invalid ownership and payloads", "[slcu]") {
    for (auto code : DiagCode::KnownCodes)
        CHECK(findDiagnosticCode(toString(code)) == code);
    DiagnosticGraph graph;
    graph.nodes.resize(3);
    for (auto& node : graph.nodes)
        node.code = toString(DiagCode::KnownCodes.front());
    graph.roots = {1};
    graph.nodes[0].notes = {2};
    graph.nodes[1].notes = {3};
    REQUIRE(validateDiagnostics(graph, {}));
    DiagnosticLimits limits;
    limits.maxDepth = 2;
    CHECK_FALSE(validateDiagnostics(graph, {}, limits));
    limits = {};
    limits.maxTextBytes = 0;
    CHECK_FALSE(validateDiagnostics(graph, {}, limits));
    limits = {};
    limits.maxEdges = 1;
    CHECK_FALSE(validateDiagnostics(graph, {}, limits));
    graph.nodes[0].notes.clear();
    graph.nodes[2].notes = {2};
    CHECK_FALSE(validateDiagnostics(graph, {}));
    graph.nodes.resize(1);
    graph.nodes[0].args.emplace_back(ValueId{});
    CHECK_FALSE(validateDiagnostics(graph, {}));
    graph.nodes[0].args.clear();
    graph.nodes[0].code = "unregistered";
    CHECK_FALSE(validateDiagnostics(graph, {}));
}

TEST_CASE("SLCU diagnostic binary framing rejects corrupt records before resolving strings",
          "[slcu]") {
    DiagnosticGraph graph;
    graph.nodes.resize(1);
    graph.roots = {1};
    auto& node = graph.nodes[0];
    node.code = toString(DiagCode::KnownCodes.front());
    node.phase = DiagnosticPhase::RegisteredUnit;
    node.location = LocationId{UINT64_MAX};
    node.args = {std::string("x\0y", 3),
                 INT64_MIN,
                 UINT64_MAX,
                 char(255),
                 ValueId{UINT64_MAX},
                 Reference{ReferenceTag::External, RecordDomain::Object, UINT64_MAX}};
    std::vector<std::string> strings;
    auto intern = [&](std::string_view str) -> nonstd::expected<StringId, std::string> {
        strings.emplace_back(str);
        return StringId{strings.size()};
    };
    size_t calls = 0;
    auto resolve = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        calls++;
        if (!id.value || id.value > strings.size())
            return nonstd::make_unexpected("missing string"s);
        return strings[size_t(id.value - 1)];
    };
    auto encoded = encodeDiagnostics(graph, intern, {});
    REQUIRE(encoded);
    auto decoded = decodeDiagnostics(*encoded, resolve, {});
    REQUIRE(decoded);
    CHECK(decoded->nodes[0].phase == DiagnosticPhase::RegisteredUnit);
    CHECK(decoded->nodes[0].location.value == UINT64_MAX);
    CHECK(decoded->nodes[0].args == node.args);
    for (size_t size = 0; size < encoded->size(); size++) {
        calls = 0;
        auto bytes = std::span(*encoded).first(size);
        CHECK_FALSE(validateDiagnosticPayload(bytes));
        CHECK_FALSE(decodeDiagnostics(bytes, resolve, {}));
        CHECK(calls == 0);
    }
    auto corrupt = [&](size_t offset, byte value) {
        auto bytes = *encoded;
        bytes[offset] = value;
        calls = 0;
        CHECK_FALSE(validateDiagnosticPayload(bytes));
        CHECK_FALSE(decodeDiagnostics(bytes, resolve, {}));
        CHECK(calls == 0);
    };
    corrupt(16, byte(3)); // phase
    corrupt(17, byte(2)); // optional count flag
    corrupt(18, byte(1)); // reserved
    corrupt(48, byte(1)); // inactive coalescing value
    corrupt(64, byte(7)); // first argument tag
    corrupt(65, byte(1)); // argument reserved
    corrupt(80, byte(1)); // inactive argument payload
    auto trailing = *encoded;
    trailing.push_back(byte(0));
    CHECK_FALSE(validateDiagnosticPayload(trailing));
    DiagnosticLimits limits;
    limits.maxNodes = 0;
    calls = 0;
    CHECK_FALSE(decodeDiagnostics(*encoded, resolve, {}, limits));
    CHECK(calls == 0);
    limits = {};
    limits.maxEdges = 0;
    CHECK_FALSE(decodeDiagnostics(*encoded, resolve, {}, limits));
    limits = {};
    limits.maxTextBytes = 0;
    CHECK_FALSE(decodeDiagnostics(*encoded, resolve, {}, limits));
    strings.clear();
    CHECK_FALSE(decodeDiagnostics(*encoded, resolve, {}));
    node.phase = DiagnosticPhase(255);
    CHECK_FALSE(encodeDiagnostics(graph, intern, {}));
}

TEST_CASE("SLCU diagnostic service records use the shared container and string table", "[slcu]") {
    DiagnosticGraph graph;
    graph.nodes.resize(1);
    graph.nodes[0].code = toString(DiagCode::KnownCodes.front());
    graph.nodes[0].args.emplace_back(graph.nodes[0].code);
    graph.roots = {1};
    std::vector<OwnedRecord> records;
    auto strings = RecordStringTable::create(records, 10, 1000);
    REQUIRE(strings);
    auto intern = [&](std::string_view text) { return strings->intern(text, records); };
    auto payload = encodeDiagnostics(graph, intern, {});
    REQUIRE(payload);
    REQUIRE(records.size() == 1); // code and argument share one StringID
    records.push_back({RecordKind::Diagnostics, 0, *payload});
    std::vector<RecordInput> inputs;
    for (auto& record : records)
        inputs.push_back({record.kind, record.id, record.payload});
    auto image = writeRecordTables(inputs, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    std::string code;
    std::span<const byte> diagnostics;
    for (size_t i = 0; i < view->getRecords().size(); i++) {
        auto& record = view->getRecords()[i];
        if (record.kind == uint32_t(RecordKind::StringBytes)) {
            auto decoded = decodeString(view->getPayload(i));
            REQUIRE(decoded);
            code = std::move(*decoded);
        }
        else if (record.kind == uint32_t(RecordKind::Diagnostics)) {
            CHECK(record.section == 12);
            diagnostics = view->getPayload(i);
        }
    }
    REQUIRE_FALSE(diagnostics.empty());
    auto resolve = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        REQUIRE(id.value == 1);
        return code;
    };
    auto decoded = decodeDiagnostics(diagnostics, resolve, {});
    REQUIRE(decoded);
    CHECK(decoded->nodes[0].args == graph.nodes[0].args);
    inputs.push_back(inputs.back());
    CHECK_FALSE(writeRecordTables(inputs, {})); // singleton cardinality
}
