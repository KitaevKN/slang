// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/PatternVarCodec.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Pattern variable restoration preserves temporary links and deferred type fixups",
          "[slcu]") {
    bool linked = GENERATE(false, true);
    std::vector<byte> bytes;
    DeclaredTypeSnapshot typeState;
    {
        Compilation producer;
        auto field = producer.emplace<PatternVarSymbol>("member", SourceLocation{},
                                                        producer.getIntType());
        auto next = producer.emplace<PatternVarSymbol>("next", SourceLocation{},
                                                       producer.getIntType());
        if (linked)
            field->nextTemp = next;
        auto state = DeclaredTypeSnapshotAccess::capture(*field->getDeclaredType());
        REQUIRE(state);
        typeState = *state;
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
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == next);
            return localReference(ObjectId{3});
        };
        auto type = [&](const DeclaredType& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == field->getDeclaredType().get());
            return localReference(ObjectId{2});
        };
        auto captured = capturePatternVar(producer, *field, {string, location, syntax, symbol},
                                          type);
        REQUIRE(captured);
        auto encoded = encodePatternVarPayload(*captured);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    Compilation destination;
    auto allocated = PatternVarSnapshotAccess::allocate(destination);
    REQUIRE(allocated);
    auto field = *allocated;
    auto next = destination.emplace<PatternVarSymbol>("next", SourceLocation{},
                                                      destination.getIntType());
    auto declaredType = field->getDeclaredType().get();
    auto string = [](StringId id) -> nonstd::expected<std::string_view, std::string> {
        CHECK(id == StringId{1});
        return "member"sv;
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{3}))
            return next;
        if (ref == localReference(ObjectId{4}))
            return field;
        return &destination.getIntType();
    };
    auto payload = decodePatternVarPayload(bytes);
    REQUIRE(payload);
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto unbound = DeclaredTypeSnapshotAccess::capture(*declaredType);
    REQUIRE(unbound);
    CHECK(unbound->type == nullptr);
    auto bad = *payload;
    bad.nextTemp = localReference(ObjectId{999});
    CHECK_FALSE(restorePatternVar(destination, *field, bad, context));
    bad.nextTemp = localReference(ObjectId{4});
    CHECK_FALSE(restorePatternVar(destination, *field, bad, context));
    REQUIRE(restorePatternVar(destination, *field, *payload, context));
    unbound = DeclaredTypeSnapshotAccess::capture(*declaredType);
    REQUIRE(unbound);
    CHECK(unbound->type == nullptr);
    typeState.parent = field;
    typeState.type = &destination.getIntType();
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*declaredType, typeState));
    CHECK(&field->getType() == &destination.getIntType());
    CHECK(field->nextTemp == (linked ? next : nullptr));
    bytes.clear();
    bytes.shrink_to_fit();
    CHECK(field->name == "member");

    CHECK(field->flags == VariableFlags::Const);
    CHECK(field->getDeclaredType().get() == declaredType);
    CHECK(field->getParentScope() == nullptr);
    CHECK_FALSE(restorePatternVar(destination, *field, *payload, context));
}
