// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SymbolCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/AttributeSymbol.h"
#include "slang/ast/symbols/VariableSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Common symbol wire payload validates kinds references and resource limits", "[slcu]") {
    SymbolPayload value;
    value.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    value.name = StringId{UINT64_MAX};
    value.syntax = SyntaxId{3};
    value.attributes = {{ReferenceTag::Local, RecordDomain::Object, 4},
                        {ReferenceTag::External, RecordDomain::Object, UINT64_MAX}};
    auto bytes = encodeSymbolPayload(value);
    REQUIRE(bytes);
    CHECK(bytes->size() == 72);
    auto decoded = decodeSymbolPayload(*bytes, 2);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    CHECK_FALSE(decodeSymbolPayload(*bytes, 1));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateSymbolPayload(std::span(*bytes).first(size)));
    for (size_t offset : {size_t(0), size_t(4), size_t(40), size_t(41), size_t(42)}) {
        auto invalid = *bytes;
        invalid[offset] = byte{0xff};
        CHECK_FALSE(validateSymbolPayload(invalid));
    }
    value.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Unknown);
    CHECK_FALSE(encodeSymbolPayload(value));
    value.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    value.attributes[0].tag = ReferenceTag::Builtin;
    CHECK_FALSE(encodeSymbolPayload(value));
    value.attributes.clear();
    value.name = {};
    CHECK_FALSE(encodeSymbolPayload(value));
}

TEST_CASE("Common symbol codec restores owned names and typed attribute edges", "[slcu]") {
    Compilation destination;
    auto constant = destination.allocConstant(ConstantValue(SVInt(32, 7, true)));
    auto attribute = destination.emplace<AttributeSymbol>("keep", SourceLocation{}, *constant);
    auto target = destination.emplace<VariableSymbol>("", SourceLocation{},
                                                      VariableLifetime::Static);
    std::vector<byte> bytes;
    std::string nameStorage;
    {
        Compilation producer;
        auto source = producer.emplace<VariableSymbol>("saved_name", SourceLocation{},
                                                       VariableLifetime::Static);
        auto originalValue = producer.allocConstant(ConstantValue(SVInt(32, 7, true)));
        auto originalAttribute = producer.emplace<AttributeSymbol>("keep", SourceLocation{},
                                                                   *originalValue);
        const AttributeSymbol* attributes[] = {originalAttribute};
        producer.setAttributes(*source, attributes);
        auto snapshot = SymbolSnapshotAccess::capture(producer, *source);
        auto string = [&](std::string_view value) -> nonstd::expected<StringId, std::string> {
            nameStorage = value;
            return StringId{1};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("unexpected syntax edge");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == originalAttribute);
            return Reference{ReferenceTag::Local, RecordDomain::Object, 9};
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        CHECK_FALSE(encodeSymbolSnapshot(snapshot, context, 0));
        CHECK_FALSE(encodeSymbolSnapshot(snapshot, context, 1, 2));
        auto encoded = encodeSymbolSnapshot(snapshot, context);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        CHECK(id.value == 1);
        return nameStorage;
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    bool wrongKind = false;
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        CHECK(ref.value == 9);
        if (wrongKind)
            return target;
        return attribute;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    CHECK_FALSE(decodeSymbolSnapshot(bytes, context, 1, 2));
    auto snapshot = decodeSymbolSnapshot(bytes, context);
    REQUIRE(snapshot);
    CHECK(snapshot->kind == SymbolKind::Variable);
    CHECK(snapshot->name == "saved_name");
    nameStorage.clear();
    REQUIRE(SymbolSnapshotAccess::restore(destination, *target, *snapshot));
    CHECK(target->name == "saved_name");
    auto attributes = destination.getAttributes(*target);
    REQUIRE(attributes.size() == 1);
    CHECK(attributes[0] == attribute);
    wrongKind = true;
    CHECK_FALSE(decodeSymbolSnapshot(bytes, context));
}
