// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/EnumTypeCodec.h"
#include "Test.h"

#include "slang/ast/ASTContext.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Enum type codec relocates base and canonical identities", "[slcu]") {
    Compilation producer;
    ASTContext astContext(producer.getRootNoFinalize(), LookupLocation::max);
    auto original = producer.emplace<EnumType>(producer, SourceLocation{}, producer.getIntType(),
                                               astContext);
    auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
        return StringId{1};
    };
    auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
        return LocationId{};
    };
    auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
        return nonstd::make_unexpected("unexpected enum syntax"s);
    };
    auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
        if (&value == original)
            return localReference(ObjectId{1});
        if (&value == &producer.getIntType())
            return localReference(ObjectId{2});
        return nonstd::make_unexpected("unexpected enum symbol"s);
    };
    auto captured = captureEnumType(producer, *original, {string, location, syntax, symbol});
    REQUIRE(captured);
    auto bytes = encodeEnumTypePayload(*captured);
    REQUIRE(bytes);
    auto payload = decodeEnumTypePayload(*bytes);
    REQUIRE(payload);

    Compilation destination;
    auto allocated = EnumTypeSnapshotAccess::allocate(destination, destination.getIntType());
    REQUIRE(allocated);
    auto& type = **allocated;
    auto readString = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        return "";
    };
    auto readLocation = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto readSyntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    bool wrongBase = false;
    auto readSymbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{1}))
            return &type;
        if (ref == localReference(ObjectId{2})) {
            if (wrongBase)
                return &destination.getRootNoFinalize();
            return &destination.getIntType();
        }
        return nullptr;
    };
    SymbolRestoreContext context{readString, readLocation, readSyntax, readSymbol};
    auto decoded = decodeEnumTypeSnapshot(*payload, context);
    REQUIRE(decoded);
    CHECK(decoded->type.canonical == &type);
    CHECK(decoded->baseType == &destination.getIntType());
    CHECK(decoded->bitWidth == 32);
    CHECK(decoded->isSigned);
    CHECK_FALSE(decoded->isFourState);
    REQUIRE(EnumTypeSnapshotAccess::restore(destination, type, *decoded));
    wrongBase = true;
    CHECK_FALSE(decodeEnumTypeSnapshot(*payload, context));
    wrongBase = false;
    payload->canonical = localReference(ObjectId{2});
    CHECK_FALSE(decodeEnumTypeSnapshot(*payload, context));
}
