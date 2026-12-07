// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/NetCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/types/NetType.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Net snapshots preserve delayed states without constructor links", "[slcu]") {
    Compilation destination;
    auto& type = destination.getNetType(TokenKind::WireKeyword);
    auto delay = destination.emplace<InvalidTimingControl>(nullptr);
    for (auto expansion : {NetSymbol::None, NetSymbol::Vectored, NetSymbol::Scalared}) {
        for (bool implicit : {false, true}) {
            for (unsigned state = 0; state < 3; state++) {
                NetSnapshot snapshot;
                snapshot.common.kind = SymbolKind::Net;
                snapshot.common.name = "signal";
                snapshot.netType = &type;
                snapshot.expansionHint = expansion;
                snapshot.isImplicit = implicit;
                if (state)
                    snapshot.delay = state == 1 ? nullptr : delay;
                auto restored = NetSnapshotAccess::restore(destination, snapshot);
                REQUIRE(restored);
                CHECK(&(*restored)->netType == &type);
                CHECK((*restored)->expansionHint == expansion);
                CHECK((*restored)->isImplicit == implicit);
                auto captured = NetSnapshotAccess::capture(destination, **restored);
                REQUIRE(captured);
                CHECK(captured->delay == snapshot.delay);
                auto declared = DeclaredTypeSnapshotAccess::capture(
                    *(*restored)->getDeclaredType());
                REQUIRE(declared);
                CHECK_FALSE(declared->hasLink);
                CHECK(declared->type == nullptr);
                if (state)
                    CHECK((*restored)->getDelay() == *snapshot.delay);
            }
        }
    }
    NetSnapshot invalid;
    invalid.common.kind = SymbolKind::Net;
    CHECK_FALSE(NetSnapshotAccess::restore(destination, invalid));
    invalid.netType = &type;
    invalid.expansionHint = NetSymbol::ExpansionHint(3);
    CHECK_FALSE(NetSnapshotAccess::restore(destination, invalid));
    invalid.expansionHint = NetSymbol::None;
    auto tree = SyntaxTree::fromText("int x;");
    invalid.common.syntax = &tree->root();
    CHECK_FALSE(NetSnapshotAccess::restore(destination, invalid));
}

TEST_CASE("Net records preserve three delay states and validate wire fields", "[slcu]") {
    NetPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Net);
    value.common.name = StringId{1};
    value.declaredType = ObjectId{UINT64_MAX};
    value.netType = localReference(ObjectId{2});
    for (uint32_t expansion = 1; expansion <= 3; expansion++) {
        for (unsigned state = 0; state < 3; state++) {
            value.expansionHint = expansion;
            value.delayInitialized = state != 0;
            value.delay = state == 2 ? localReference(ObjectId{3}) : Reference{};
            auto bytes = encodeNetPayload(value);
            REQUIRE(bytes);
            auto decoded = decodeNetPayload(*bytes);
            REQUIRE(decoded);
            CHECK(decoded->expansionHint == expansion);
            CHECK(decoded->delayInitialized == value.delayInitialized);
            CHECK(decoded->delay == value.delay);
            for (size_t size = 0; size < bytes->size(); size++)
                CHECK_FALSE(validateNetPayload(std::span(*bytes).first(size)));
            auto bad = *bytes;
            bad[bad.size() - 9] = byte{1};
            CHECK_FALSE(validateNetPayload(bad));
            bytes->push_back(byte{0});
            CHECK_FALSE(validateNetPayload(*bytes));
        }
    }
    value.delayInitialized = false;
    CHECK_FALSE(encodeNetPayload(value));
    value.delay = {};
    value.expansionHint = 4;
    CHECK_FALSE(encodeNetPayload(value));
    value.expansionHint = 1;
    value.netType = {};
    CHECK_FALSE(encodeNetPayload(value));
    value.netType = {ReferenceTag::Builtin, RecordDomain::Object, 7};
    const BuiltinReference builtins[] = {{RecordDomain::Object, 7}};
    CHECK_FALSE(encodeNetPayload(value));
    REQUIRE(encodeNetPayload(value, builtins));
    value.delayInitialized = true;
    value.delay = value.netType;
    CHECK_FALSE(encodeNetPayload(value, builtins));
    value.delay = {};
    value.common.attributes = {localReference(ObjectId{9})};
    value.portBackrefs = {localReference(ObjectId{10}), localReference(ObjectId{10})};
    auto bytes = encodeNetPayload(value, builtins);
    REQUIRE(bytes);
    CHECK_FALSE(decodeNetPayload(*bytes, builtins, 2));
    auto decoded = decodeNetPayload(*bytes, builtins, 3);
    REQUIRE(decoded);
    CHECK(decoded->portBackrefs == value.portBackrefs);
}

TEST_CASE("Net codec remaps types and cached delays after producer destruction", "[slcu]") {
    std::vector<std::vector<byte>> records;
    {
        Compilation producer;
        auto& type = producer.getNetType(TokenKind::WireKeyword);
        auto delay = producer.emplace<InvalidTimingControl>(nullptr);
        auto string = [](std::string_view text) -> nonstd::expected<StringId, std::string> {
            CHECK(text == "n");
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
            CHECK(&value == &type);
            return localReference(ObjectId{2});
        };
        auto declared = [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
            return localReference(ObjectId{3});
        };
        auto timing = [&](const TimingControl& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == delay);
            return localReference(ObjectId{4});
        };
        for (unsigned state = 0; state < 3; state++) {
            NetSnapshot snapshot;
            snapshot.common.kind = SymbolKind::Net;
            snapshot.common.name = "n";
            snapshot.netType = &type;
            snapshot.expansionHint = NetSymbol::Scalared;
            snapshot.isImplicit = true;
            if (state)
                snapshot.delay = state == 1 ? nullptr : delay;
            auto net = NetSnapshotAccess::restore(producer, snapshot);
            REQUIRE(net);
            auto payload = captureNet(producer, **net, {string, location, syntax, symbol}, declared,
                                      timing);
            REQUIRE(payload);
            auto bytes = encodeNetPayload(*payload);
            REQUIRE(bytes);
            records.push_back(std::move(*bytes));
            CHECK_FALSE(captureNet(producer, **net, {string, location, syntax, symbol}, declared,
                                   timing, {}, 100, 0));
        }
    }
    Compilation destination;
    auto& type = destination.getNetType(TokenKind::WireKeyword);
    auto delay = destination.emplace<InvalidTimingControl>(nullptr);
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> { return "n"sv; };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref == localReference(ObjectId{2}) ? &type : nullptr;
    };
    auto timing = [&](const Reference& ref) -> const TimingControl* {
        return ref == localReference(ObjectId{4}) ? delay : nullptr;
    };
    for (unsigned state = 0; state < 3; state++) {
        auto payload = decodeNetPayload(records[state]);
        REQUIRE(payload);
        auto snapshot = decodeNetSnapshot(*payload, {string, location, syntax, symbol}, timing);
        REQUIRE(snapshot);
        auto net = NetSnapshotAccess::restore(destination, *snapshot);
        REQUIRE(net);
        CHECK(&(*net)->netType == &type);
        CHECK((*net)->expansionHint == NetSymbol::Scalared);
        CHECK((*net)->isImplicit);
        auto cached = NetSnapshotAccess::capture(destination, **net);
        REQUIRE(cached);
        CHECK(cached->delay.has_value() == (state != 0));
        if (state)
            CHECK((*net)->getDelay() == (state == 1 ? nullptr : delay));
        payload->netType = localReference(ObjectId{99});
        CHECK_FALSE(decodeNetSnapshot(*payload, {string, location, syntax, symbol}, timing));
        payload->netType = localReference(ObjectId{2});
        payload->delayInitialized = true;
        payload->delay = localReference(ObjectId{99});
        CHECK_FALSE(decodeNetSnapshot(*payload, {string, location, syntax, symbol}, timing));
    }
}
