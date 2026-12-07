// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/SemanticRestore.h"
#include "../../../source/serialization/TransparentMemberCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Transparent member records preserve required typed references", "[slcu]") {
    TransparentMemberPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TransparentMember);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.wrapped = localReference(ObjectId{2});
    auto bytes = encodeTransparentMemberPayload(value);
    REQUIRE(bytes);
    REQUIRE(validateTransparentMemberPayload(*bytes));
    auto decoded = decodeTransparentMemberPayload(*bytes, {}, 1);
    REQUIRE(decoded);
    CHECK(decoded->common == value.common);
    CHECK(decoded->wrapped == value.wrapped);
    CHECK_FALSE(decodeTransparentMemberPayload(*bytes, {}, 0));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateTransparentMemberPayload(std::span(*bytes).first(size)));
    auto invalid = *bytes;
    invalid.push_back(byte{0});
    CHECK_FALSE(validateTransparentMemberPayload(invalid));
    invalid = *bytes;
    invalid[invalid.size() - 14] = byte{1};
    CHECK_FALSE(validateTransparentMemberPayload(invalid));
    value.wrapped = {};
    CHECK_FALSE(encodeTransparentMemberPayload(value));
    BuiltinReference builtin{RecordDomain::Object, 103};
    value.wrapped = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    CHECK_FALSE(encodeTransparentMemberPayload(value));
    bytes = encodeTransparentMemberPayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateTransparentMemberPayload(*bytes));
    CHECK_FALSE(decodeTransparentMemberPayload(*bytes));
    CHECK(decodeTransparentMemberPayload(*bytes, std::span(&builtin, 1)));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    CHECK_FALSE(encodeTransparentMemberPayload(value, std::span(&builtin, 1)));
}

TEST_CASE("Transparent member restore fixes fields without inserting or resolving the target",
          "[slcu]") {
    Compilation compilation;
    auto target = compilation.emplace<VariableSymbol>("target", SourceLocation{},
                                                      VariableLifetime::Static);
    auto other = compilation.emplace<VariableSymbol>("other", SourceLocation{},
                                                     VariableLifetime::Static);
    auto member = compilation.emplace<TransparentMemberSymbol>(*target);
    TransparentMemberPayload payload;
    payload.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TransparentMember);
    payload.common.name = StringId{1};
    payload.wrapped = localReference(ObjectId{2});
    auto string = [](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (id.value != 1)
            return nonstd::make_unexpected("missing test string"s);
        return "alias"sv;
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{2}))
            return target;
        if (ref == localReference(ObjectId{3}))
            return other;
        return nullptr;
    };
    SymbolRestoreContext restore{string, location, syntax, symbol};
    auto invalid = payload;
    invalid.wrapped = localReference(ObjectId{3});
    CHECK_FALSE(restoreTransparentMember(compilation, *member, invalid, restore));
    CHECK(member->name == "target");
    REQUIRE(restoreTransparentMember(compilation, *member, payload, restore));
    CHECK(member->name == "alias");
    CHECK(&member->wrapped == target);
    CHECK(target->name == "target");
    CHECK(member->getParentScope() == nullptr);
    CHECK(target->getParentScope() == nullptr);
    CHECK_FALSE(compilation.isFinalized());

    auto internString = [](std::string_view text) -> nonstd::expected<StringId, std::string> {
        CHECK(text == "alias");
        return StringId{1};
    };
    auto internLocation = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
        return LocationId{};
    };
    auto internSyntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
        FAIL("unexpected syntax capture");
        return SyntaxId{};
    };
    auto internSymbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
        CHECK(&value == target);
        return localReference(ObjectId{2});
    };
    SymbolCaptureContext capture{internString, internLocation, internSyntax, internSymbol};
    auto captured = captureTransparentMember(compilation, *member, capture);
    REQUIRE(captured);
    CHECK(captured->common == payload.common);
    CHECK(captured->wrapped == payload.wrapped);
    CHECK_FALSE(captureTransparentMember(compilation, *member, capture, {}, 0, 4));
}

TEST_CASE("Transparent allocation orders immutable dependencies and rejects cycles", "[slcu]") {
    auto check = [](bool cycle, bool missing, uint64_t maxDepth) {
        BuiltinReference root{RecordDomain::Object, 1};
        auto builtins = std::span(&root, 1);
        TransparentMemberPayload first;
        first.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TransparentMember);
        first.common.name = StringId{1};
        first.wrapped = localReference(ObjectId{missing ? 99u : 3u});
        TransparentMemberPayload second;
        second.common.kind = first.common.kind;
        second.common.name = StringId{2};
        second.wrapped = cycle ? localReference(ObjectId{2})
                               : Reference{ReferenceTag::Builtin, RecordDomain::Object, 1};
        auto firstBytes = encodeTransparentMemberPayload(first, builtins);
        auto secondBytes = encodeTransparentMemberPayload(second, builtins);
        REQUIRE(firstBytes);
        REQUIRE(secondBytes);
        RecordInput records[] = {{RecordKind::TransparentMember, 2, *firstBytes},
                                 {RecordKind::TransparentMember, 3, *secondBytes}};
        auto bytes = writeRecordTables(records, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        Compilation compilation;
        auto table = RestoredSymbolTable::create(compilation, *view, builtins);
        REQUIRE(table);
        auto string = [](StringId id) -> nonstd::expected<std::string_view, std::string> {
            return id.value == 1 ? "outer"sv : "inner"sv;
        };
        auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
            return SourceLocation{};
        };
        auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
        auto symbol = [&](const Reference& ref) -> const Symbol* {
            if (ref == Reference{ReferenceTag::Builtin, RecordDomain::Object, 1})
                return &compilation.getRootNoFinalize();
            return nullptr;
        };
        auto type = [](const Reference&) -> const DeclaredType* { return nullptr; };
        auto expression = [](const Reference&) -> const Expression* { return nullptr; };
        auto statement = [](const Reference&) -> const Statement* { return nullptr; };
        auto timing = [](const Reference&) -> const TimingControl* { return nullptr; };
        auto dimensions = [](const Reference&) -> const VariableDimensions* { return nullptr; };
        auto library = [](const Reference&) -> const SourceLibrary* { return nullptr; };
        auto value = [](ValueId) -> const ConstantValue* { return nullptr; };
        auto tree = [](const Reference&) -> const SyntaxTree* { return nullptr; };
        SemanticRestoreContext context{string,     location,  syntax,  symbol,     type,
                                       expression, statement, timing,  dimensions, library,
                                       value,      tree,      builtins};
        SyntaxGraphLimits limits;
        limits.maxDepth = maxDepth;
        auto result = allocateSemanticSymbols(compilation, *view, *table, context, limits);
        if (cycle || missing || maxDepth < 2) {
            REQUIRE_FALSE(result);
            CHECK_FALSE(table->allBound());
            CHECK_FALSE(compilation.isFinalized());
            return;
        }
        REQUIRE(result);
        REQUIRE(table->allBound());
        auto outer = table->getSymbol(ObjectId{2});
        auto inner = table->getSymbol(ObjectId{3});
        REQUIRE(outer);
        REQUIRE(inner);
        CHECK(&outer->as<TransparentMemberSymbol>().wrapped == inner);
        CHECK(&inner->as<TransparentMemberSymbol>().wrapped == &compilation.getRootNoFinalize());
        REQUIRE(restoreSemanticSymbol(compilation, *view, *table, ObjectId{2}, context));
        REQUIRE(restoreSemanticSymbol(compilation, *view, *table, ObjectId{3}, context));
        CHECK(outer->name == "outer");
        CHECK(inner->name == "inner");
        CHECK(outer->getParentScope() == nullptr);
        CHECK(inner->getParentScope() == nullptr);
    };
    check(false, false, 2);
    check(false, false, 1);
    check(true, false, 8);
    check(false, true, 8);
}
