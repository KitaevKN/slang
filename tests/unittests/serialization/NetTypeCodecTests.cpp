// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeRecords.h"
#include "../../../source/serialization/NetTypeCodec.h"
#include "../../../source/serialization/SourceGraphCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/SubroutineSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("User net type records preserve cache states and validate embedded ownership", "[slcu]") {
    NetTypePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::NetType);
    value.common.name = StringId{1};
    value.declaredType = ObjectId{UINT64_MAX};
    for (unsigned resolver = 0; resolver < 3; resolver++) {
        for (unsigned alias = 0; alias < 3; alias++) {
            value.resolverInitialized = resolver != 0;
            value.aliasInitialized = alias != 0;
            value.resolver = resolver == 2 ? localReference(ObjectId{3}) : Reference{};
            value.aliasTarget = alias == 2 ? localReference(ObjectId{4}) : Reference{};
            auto bytes = encodeNetTypePayload(value);
            REQUIRE(bytes);
            auto decoded = decodeNetTypePayload(*bytes);
            REQUIRE(decoded);
            CHECK(decoded->resolverInitialized == value.resolverInitialized);
            CHECK(decoded->aliasInitialized == value.aliasInitialized);
            CHECK(decoded->resolver == value.resolver);
            CHECK(decoded->aliasTarget == value.aliasTarget);
            for (size_t size = 0; size < bytes->size(); size++)
                CHECK_FALSE(validateNetTypePayload(std::span(*bytes).first(size)));
            auto bad = *bytes;
            bad.back() = byte{1};
            CHECK_FALSE(validateNetTypePayload(bad));
            bad = *bytes;
            bad[bad.size() - 8] = byte{2};
            CHECK_FALSE(validateNetTypePayload(bad));
            bytes->push_back(byte{0});
            CHECK_FALSE(validateNetTypePayload(*bytes));
        }
    }
    value.resolverInitialized = false;
    CHECK_FALSE(encodeNetTypePayload(value));
    value.resolver = {};
    value.aliasInitialized = false;
    CHECK_FALSE(encodeNetTypePayload(value));
    value.aliasTarget = {};
    value.common.attributes = {localReference(ObjectId{9})};
    auto bytes = encodeNetTypePayload(value);
    REQUIRE(bytes);
    CHECK_FALSE(decodeNetTypePayload(*bytes, {}, 0));
    DeclaredTypePayload declared;
    declared.parent = localReference(ObjectId{1});
    std::vector<OwnedRecord> records = {{RecordKind::NetType, 1, *bytes},
                                        {RecordKind::DeclaredType, UINT64_MAX,
                                         *encodeDeclaredTypePayload(declared)}};
    auto index = [&](const std::vector<OwnedRecord>& input, uint64_t maxOwners = 1,
                     uint64_t maxEntries = 1) {
        std::vector<RecordInput> refs;
        for (auto& record : input)
            refs.push_back({record.kind, record.id, record.payload});
        auto image = writeRecordTables(refs, {});
        REQUIRE(image);
        auto view = RecordTableView::read(*image);
        REQUIRE(view);
        return indexDeclaredTypeOwners(*view, {}, maxOwners, maxEntries);
    };
    auto owners = index(records);
    REQUIRE(owners);
    REQUIRE(owners->size() == 1);
    CHECK(owners->front().declaredType == value.declaredType);
    CHECK_FALSE(index(records, 0));
    CHECK_FALSE(index(records, 1, 0));
    declared.parent = localReference(ObjectId{2});
    records.back().payload = *encodeDeclaredTypePayload(declared);
    CHECK_FALSE(index(records));
    records.pop_back();
    CHECK_FALSE(index(records));
    value.aliasInitialized = true;
    value.aliasTarget = {ReferenceTag::Builtin, RecordDomain::Object, 7};
    CHECK_FALSE(encodeNetTypePayload(value));
    const BuiltinReference builtins[] = {{RecordDomain::Object, 7}};
    REQUIRE(encodeNetTypePayload(value, builtins));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TypeAlias);
    CHECK_FALSE(encodeNetTypePayload(value, builtins));
}

TEST_CASE("User net type codec remaps independent cached references after producer destruction",
          "[slcu]") {
    std::vector<std::vector<byte>> records;
    {
        Compilation producer;
        auto resolver = producer.getStdPackage()
                            .getUnelaboratedNameMap()
                            .at("randomize")
                            ->as_if<SubroutineSymbol>();
        REQUIRE(resolver);
        auto target = producer.emplace<NetType>("target", SourceLocation{});
        auto string = [](std::string_view text) -> nonstd::expected<StringId, std::string> {
            CHECK(text == "T");
            return StringId{1};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("no syntax should be accessed");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            REQUIRE((&value == resolver || &value == target));
            return localReference(ObjectId{&value == resolver ? 3u : 4u});
        };
        auto declared = [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
            return localReference(ObjectId{2});
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        CHECK_FALSE(captureNetType(producer, producer.getWireNetType(), context, declared));
        for (unsigned r = 0; r < 3; r++) {
            for (unsigned a = 0; a < 3; a++) {
                NetTypeSnapshot state;
                state.common.kind = SymbolKind::NetType;
                state.common.name = "T";
                if (r)
                    state.resolver = r == 1 ? nullptr : resolver;
                if (a)
                    state.aliasTarget = a == 1 ? nullptr : target;
                auto type = NetTypeSnapshotAccess::restore(producer, state);
                REQUIRE(type);
                auto payload = captureNetType(producer, **type, context, declared);
                REQUIRE(payload);
                auto bytes = encodeNetTypePayload(*payload);
                REQUIRE(bytes);
                records.push_back(std::move(*bytes));
                CHECK_FALSE(captureNetType(producer, **type, context, declared, {}, 100, 0));
                auto missing = [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
                    return Reference{};
                };
                CHECK_FALSE(captureNetType(producer, **type, context, missing));
            }
        }
    }
    Compilation destination;
    auto resolver = destination.getStdPackage()
                        .getUnelaboratedNameMap()
                        .at("randomize")
                        ->as_if<SubroutineSymbol>();
    REQUIRE(resolver);
    auto target = destination.emplace<NetType>("target", SourceLocation{});
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> { return "T"sv; };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{3}))
            return resolver;
        return ref == localReference(ObjectId{4}) ? target : nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    for (unsigned r = 0; r < 3; r++) {
        for (unsigned a = 0; a < 3; a++) {
            auto payload = decodeNetTypePayload(records[r * 3 + a]);
            REQUIRE(payload);
            auto snapshot = decodeNetTypeSnapshot(*payload, context);
            REQUIRE(snapshot);
            auto type = NetTypeSnapshotAccess::restore(destination, *snapshot);
            REQUIRE(type);
            auto captured = NetTypeSnapshotAccess::capture(destination, **type);
            REQUIRE(captured);
            CHECK(captured->resolver.has_value() == (r != 0));
            CHECK(captured->aliasTarget.has_value() == (a != 0));
            if (r)
                CHECK((*type)->getResolutionFunction() == (r == 1 ? nullptr : resolver));
            if (a)
                CHECK((*type)->getAliasTarget() == (a == 1 ? nullptr : target));
            payload->resolverInitialized = true;
            payload->resolver = localReference(ObjectId{4});
            CHECK_FALSE(decodeNetTypeSnapshot(*payload, context));
            payload->resolver = {};
            payload->aliasInitialized = true;
            payload->aliasTarget = localReference(ObjectId{3});
            CHECK_FALSE(decodeNetTypeSnapshot(*payload, context));
            payload->aliasTarget = localReference(ObjectId{99});
            CHECK_FALSE(decodeNetTypeSnapshot(*payload, context));
        }
    }
}
