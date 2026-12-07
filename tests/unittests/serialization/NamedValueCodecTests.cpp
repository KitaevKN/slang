// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/NamedValueCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Named value codec checks required typed symbol references", "[slcu]") {
    BuiltinReference codes[] = {{RecordDomain::Object, 103}};
    std::vector<byte> bytes;
    {
        Compilation producer;
        auto variable = producer.emplace<VariableSymbol>("value", SourceLocation{},
                                                         VariableLifetime::Static);
        variable->getDeclaredType()->setType(producer.getIntType());
        auto expression = producer.emplace<NamedValueExpression>(*variable, SourceRange{});
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            FAIL("unexpected string reference");
            return StringId{};
        };
        auto location = [](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
            CHECK(loc == SourceLocation{});
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("unexpected syntax reference");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            if (&value == variable)
                return localReference(ObjectId{2});
            CHECK(&value == &producer.getIntType());
            return Reference{ReferenceTag::Builtin, RecordDomain::Object, 103};
        };
        auto value = [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
            FAIL("unexpected constant reference");
            return ValueId{};
        };
        auto payload = captureNamedValue(producer, *expression, {string, location, syntax, symbol},
                                         value, codes);
        REQUIRE(payload);
        auto encoded = encodeNamedValuePayload(*payload, codes);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    REQUIRE(validateNamedValuePayload(bytes));
    CHECK_FALSE(decodeNamedValuePayload(bytes));
    for (size_t size = 0; size < bytes.size(); size++)
        CHECK_FALSE(validateNamedValuePayload(std::span(bytes).first(size)));
    auto payload = decodeNamedValuePayload(bytes, codes);
    REQUIRE(payload);
    auto bad = *payload;
    bad.symbol = {};
    CHECK_FALSE(encodeNamedValuePayload(bad, codes));
    bad = *payload;
    bad.symbol = localReference(SyntaxId{2});
    CHECK_FALSE(encodeNamedValuePayload(bad, codes));
    bad = *payload;
    bad.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::HierarchicalValue);
    CHECK_FALSE(encodeNamedValuePayload(bad, codes));
    bytes.push_back(byte{0});
    CHECK_FALSE(validateNamedValuePayload(bytes));
    Compilation destination;
    auto variable = destination.emplace<VariableSymbol>("value", SourceLocation{},
                                                        VariableLifetime::Static);
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        return std::string_view{};
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{2}))
            return variable;
        if (ref == Reference{ReferenceTag::Builtin, RecordDomain::Object, 103})
            return &destination.getIntType();
        return nullptr;
    };
    auto value = [](ValueId) -> const ConstantValue* { return nullptr; };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto snapshot = decodeNamedValueSnapshot(*payload, context, value, codes);
    REQUIRE(snapshot);
    CHECK(snapshot->symbol == variable);
    auto restored = NamedValueSnapshotAccess::restore(destination, *snapshot);
    REQUIRE(restored);
    CHECK(&(*restored)->symbol == variable);
    auto declared = DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType());
    REQUIRE(declared);
    CHECK(declared->type == nullptr);
    bad = *payload;
    bad.symbol = bad.common.type;
    CHECK_FALSE(decodeNamedValueSnapshot(bad, context, value, codes));
    bad.symbol = localReference(ObjectId{999});
    CHECK_FALSE(decodeNamedValueSnapshot(bad, context, value, codes));
}
