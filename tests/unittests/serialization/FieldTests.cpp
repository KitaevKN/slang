// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/FieldCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Field records preserve full offsets indexes and randomization modes", "[slcu]") {
    FieldPayload payload;
    payload.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Field);
    payload.common.name = StringId{1};
    payload.declaredType = ObjectId{2};
    payload.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Automatic);
    payload.bitOffset = UINT64_MAX;
    payload.fieldIndex = UINT32_MAX;
    for (auto mode : {RandMode::None, RandMode::Rand, RandMode::RandC}) {
        payload.randMode = *WireEnum<RandMode>::encode(mode);
        auto encoded = encodeFieldPayload(payload);
        REQUIRE(encoded);
        CHECK(validateFieldPayload(*encoded));
        auto decoded = decodeFieldPayload(*encoded);
        REQUIRE(decoded);
        CHECK(decoded->bitOffset == UINT64_MAX);
        CHECK(decoded->fieldIndex == UINT32_MAX);
        CHECK(decoded->randMode == payload.randMode);
        CHECK(decoded->declaredType == payload.declaredType);
        for (size_t size = 0; size < encoded->size(); size++)
            CHECK_FALSE(validateFieldPayload(std::span(*encoded).first(size)));
        encoded->push_back(byte{0});
        CHECK_FALSE(decodeFieldPayload(*encoded));
    }
    payload.randMode = UINT32_MAX;
    CHECK_FALSE(encodeFieldPayload(payload));
    payload.randMode = *WireEnum<RandMode>::encode(RandMode::None);
    payload.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    CHECK_FALSE(encodeFieldPayload(payload));
    payload.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Field);
    payload.declaredType = {};
    CHECK_FALSE(encodeFieldPayload(payload));
}

TEST_CASE("Field restoration reuses embedded variable state without type binding", "[slcu]") {
    std::vector<byte> bytes;
    {
        Compilation producer;
        auto field = producer.emplace<FieldSymbol>("member", SourceLocation{}, 71, 3);
        field->randMode = RandMode::RandC;
        field->flags = VariableFlags::Const;
        auto string = [](std::string_view value) -> nonstd::expected<StringId, std::string> {
            CHECK(value == "member");
            return StringId{1};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("field has no syntax");
            return SyntaxId{};
        };
        auto symbol = [](const Symbol&) -> nonstd::expected<Reference, std::string> {
            FAIL("field has no attributes or ports");
            return Reference{};
        };
        auto type = [&](const DeclaredType& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == field->getDeclaredType().get());
            return localReference(ObjectId{2});
        };
        auto captured = captureField(producer, *field, {string, location, syntax, symbol}, type);
        REQUIRE(captured);
        auto encoded = encodeFieldPayload(*captured);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    Compilation destination;
    auto field = destination.emplace<FieldSymbol>("", SourceLocation{}, 0, 0);
    auto declaredType = field->getDeclaredType().get();
    auto string = [](StringId id) -> nonstd::expected<std::string_view, std::string> {
        CHECK(id == StringId{1});
        return "member"sv;
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [](const Reference&) -> const Symbol* { return nullptr; };
    auto payload = decodeFieldPayload(bytes);
    REQUIRE(payload);
    SymbolRestoreContext context{string, location, syntax, symbol};
    REQUIRE(restoreField(destination, *field, *payload, context));
    bytes.clear();
    bytes.shrink_to_fit();
    CHECK(field->name == "member");
    CHECK(field->bitOffset == 71);
    CHECK(field->fieldIndex == 3);
    CHECK(field->randMode == RandMode::RandC);
    CHECK(field->flags == VariableFlags::Const);
    CHECK(field->getDeclaredType().get() == declaredType);
    CHECK(field->getParentScope() == nullptr);
    CHECK_FALSE(restoreField(destination, *field, *payload, context));
}
