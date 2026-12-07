// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ParameterCodec.h"
#include "Test.h"

#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

namespace {
ParameterPayload syntaxParameter() {
    ParameterPayload value;
    value.name = StringId{1};
    value.syntax = SyntaxId{2};
    value.declaration = SyntaxId{3};
    value.attributes = {SyntaxId{4}};
    return value;
}
} // namespace

TEST_CASE("Parameter declaration records preserve active alternatives", "[slcu]") {
    auto value = syntaxParameter();
    for (auto kind : {ParameterPayload::Kind::SyntaxValue, ParameterPayload::Kind::SyntaxType}) {
        value.kind = kind;
        auto bytes = encodeParameterPayload(value);
        REQUIRE(bytes);
        CHECK(bytes->size() == 88);
        auto decoded = decodeParameterPayload(*bytes, {}, 1);
        REQUIRE(decoded);
        CHECK(*decoded == value);
        CHECK_FALSE(decodeParameterPayload(*bytes, {}, 0));
    }
    value = {};
    value.name = StringId{1};
    value.kind = ParameterPayload::Kind::GivenValue;
    value.type = {ReferenceTag::Builtin, RecordDomain::Object, 7};
    value.initializer = {ReferenceTag::External, RecordDomain::Object, UINT64_MAX};
    BuiltinReference builtins[] = {{RecordDomain::Object, 7}};
    CHECK_FALSE(encodeParameterPayload(value));
    auto bytes = encodeParameterPayload(value, builtins);
    REQUIRE(bytes);
    CHECK(validateParameterPayload(*bytes));
    CHECK_FALSE(decodeParameterPayload(*bytes));
    auto decoded = decodeParameterPayload(*bytes, builtins);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    value.initializer = {};
    CHECK_FALSE(encodeParameterPayload(value, builtins));
    value.isPort = true;
    REQUIRE(encodeParameterPayload(value, builtins));
    value.isLocal = true;
    CHECK_FALSE(encodeParameterPayload(value, builtins));
    value.kind = ParameterPayload::Kind::GivenType;
    REQUIRE(encodeParameterPayload(value, builtins));
    value.type = {};
    CHECK_FALSE(encodeParameterPayload(value));
    value.isLocal = false;
    bytes = encodeParameterPayload(value);
    REQUIRE(bytes);
    CHECK(bytes->size() == 80);
    decoded = decodeParameterPayload(*bytes);
    REQUIRE(decoded);
    CHECK(*decoded == value);
}

TEST_CASE("Parameter declaration records reject inactive fields and malformed framing", "[slcu]") {
    auto value = syntaxParameter();
    auto bytes = encodeParameterPayload(value);
    REQUIRE(bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateParameterPayload(std::span(*bytes).first(size)));
    for (size_t offset : {size_t(0), size_t(1), size_t(2), size_t(3), size_t(40), size_t(41),
                          size_t(42), size_t(56), size_t(72)}) {
        auto invalid = *bytes;
        invalid[offset] = byte{0xff};
        CHECK_FALSE(validateParameterPayload(invalid));
    }
    bytes->push_back(byte{0});
    CHECK_FALSE(validateParameterPayload(*bytes));
    value.type = {ReferenceTag::Local, RecordDomain::Object, 1};
    CHECK_FALSE(encodeParameterPayload(value));
    value = syntaxParameter();
    value.attributes = {SyntaxId{}};
    CHECK_FALSE(encodeParameterPayload(value));
    value = syntaxParameter();
    value.declaration = {};
    CHECK_FALSE(encodeParameterPayload(value));
}

TEST_CASE("Parameter codec preserves declarations and remaps native types", "[slcu]") {
    auto tree = SyntaxTree::fromText(
        "module m #(parameter int N = 2, parameter type T = int); endmodule");
    Compilation destination;
    std::vector<std::vector<byte>> records;
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> nodes;
    DefinitionSnapshot definitionState;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto& definition = producer.getDefinitions()[0]->as<DefinitionSymbol>();
        auto snapshot = DefinitionSnapshotAccess::capture(definition);
        REQUIRE(snapshot);
        ParameterSnapshot given;
        given.name = "given";
        given.isPort = true;
        given.value = ParameterSnapshot::GivenValue{&producer.getIntType(), nullptr};
        snapshot->parameters.push_back(given);
        given.value = ParameterSnapshot::GivenType{&producer.getIntType()};
        snapshot->parameters.push_back(given);
        given.value = ParameterSnapshot::GivenType{nullptr};
        snapshot->parameters.push_back(given);
        auto string = [&](std::string_view value) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(value);
            return StringId{strings.size()};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [&](const SyntaxNode& value) -> nonstd::expected<SyntaxId, std::string> {
            nodes.push_back(&value);
            return SyntaxId{nodes.size()};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == &producer.getIntType());
            return Reference{ReferenceTag::Local, RecordDomain::Object, 1};
        };
        auto expression = [](const Expression&) -> nonstd::expected<Reference, std::string> {
            FAIL("unexpected initializer");
            return Reference{};
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        for (auto& parameter : snapshot->parameters) {
            auto payload = captureParameter(parameter, context, expression);
            REQUIRE(payload);
            auto encoded = encodeParameterPayload(*payload);
            REQUIRE(encoded);
            records.push_back(std::move(*encoded));
        }
        CHECK_FALSE(captureParameter(given, context, expression, {}, 1, 0));
        definitionState = std::move(*snapshot);
    }
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        return strings.at(size_t(id.value - 1));
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    bool missingSyntax = false;
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        return missingSyntax ? nullptr : nodes.at(size_t(id.value - 1));
    };
    bool wrongType = false;
    auto symbol = [&](const Reference&) -> const Symbol* {
        return wrongType ? nullptr : &destination.getIntType();
    };
    auto expression = [](const Reference&) -> const Expression* { return nullptr; };
    SymbolRestoreContext context{string, location, syntax, symbol};
    std::vector<ParameterSnapshot> restored;
    for (auto& record : records) {
        auto payload = decodeParameterPayload(record);
        REQUIRE(payload);
        auto result = restoreParameter(*payload, context, expression);
        REQUIRE(result);
        restored.push_back(std::move(*result));
    }
    REQUIRE(restored.size() == 5);
    CHECK(std::holds_alternative<ParameterSnapshot::SyntaxValue>(restored[0].value));
    CHECK(std::holds_alternative<ParameterSnapshot::SyntaxType>(restored[1].value));
    CHECK(std::get<ParameterSnapshot::GivenValue>(restored[2].value).type ==
          &destination.getIntType());
    CHECK(std::get<ParameterSnapshot::GivenType>(restored[3].value).type ==
          &destination.getIntType());
    CHECK(std::get<ParameterSnapshot::GivenType>(restored[4].value).type == nullptr);
    auto payload = decodeParameterPayload(records[0]);
    REQUIRE(payload);
    missingSyntax = true;
    CHECK_FALSE(restoreParameter(*payload, context, expression));
    missingSyntax = false;
    std::swap(payload->syntax, payload->declaration);
    CHECK_FALSE(restoreParameter(*payload, context, expression));
    payload = decodeParameterPayload(records[2]);
    REQUIRE(payload);
    wrongType = true;
    CHECK_FALSE(restoreParameter(*payload, context, expression));
    strings.clear();
    CHECK(restored[0].name == "N");
    CHECK(restored[1].name == "T");
    definitionState.parameters = std::move(restored);
    CompilationUnitSnapshot unitState;
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       unitState);
    REQUIRE(unit);
    definitionState.parent = *unit;
    definitionState.defaultNetType = &destination.getWireNetType();
    definitionState.sourceLibrary = &destination.getDefaultLibrary();
    auto definition = DefinitionSnapshotAccess::restore(destination, definitionState);
    REQUIRE(definition);
    REQUIRE((*definition)->parameters.size() == 5);
    CHECK((*definition)->parameters[0].name == "N");
    CHECK((*definition)->parameters[1].isTypeParam);
    CHECK((*definition)->parameters[2].givenType == &destination.getIntType());
    CHECK((*definition)->parameters[3].givenType == &destination.getIntType());
    CHECK((*definition)->parameters[4].givenType == nullptr);
}

TEST_CASE("Given parameter initializer edges preserve destination expression identity", "[slcu]") {
    Compilation destination;
    BumpAllocator alloc;
    IntegerLiteral target(alloc, destination.getIntType(), SVInt(32, 19, true), false, {});
    ParameterPayload payload;
    {
        Compilation producer;
        BumpAllocator producerAlloc;
        IntegerLiteral original(producerAlloc, producer.getIntType(), SVInt(32, 19, true), false,
                                {});
        ParameterSnapshot parameter;
        parameter.name = "N";
        parameter.isLocal = true;
        parameter.value = ParameterSnapshot::GivenValue{&producer.getIntType(), &original};
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            return StringId{1};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("unexpected syntax");
            return SyntaxId{};
        };
        auto symbol = [](const Symbol&) -> nonstd::expected<Reference, std::string> {
            return Reference{ReferenceTag::Local, RecordDomain::Object, 1};
        };
        bool nullIdentity = true;
        auto expression = [&](const Expression& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == &original);
            return nullIdentity ? Reference{}
                                : Reference{ReferenceTag::Local, RecordDomain::Object, 2};
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        CHECK_FALSE(captureParameter(parameter, context, expression));
        nullIdentity = false;
        auto captured = captureParameter(parameter, context, expression);
        REQUIRE(captured);
        auto bytes = encodeParameterPayload(*captured);
        REQUIRE(bytes);
        auto decoded = decodeParameterPayload(*bytes);
        REQUIRE(decoded);
        payload = std::move(*decoded);
    }
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> { return "N"sv; };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference&) -> const Symbol* { return &destination.getIntType(); };
    bool missing = true;
    auto expression = [&](const Reference& ref) -> const Expression* {
        CHECK(ref.value == 2);
        return missing ? nullptr : &target;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    CHECK_FALSE(restoreParameter(payload, context, expression));
    missing = false;
    auto restored = restoreParameter(payload, context, expression);
    REQUIRE(restored);
    CHECK(std::get<ParameterSnapshot::GivenValue>(restored->value).initializer == &target);
    CHECK(std::get<ParameterSnapshot::GivenValue>(restored->value).type ==
          &destination.getIntType());
}
