// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ArrayTypeCodec.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/SemanticRestore.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Array element allocation handles forward dependencies cycles and limits", "[slcu]") {
    auto kind = GENERATE(SymbolKind::PackedArrayType, SymbolKind::FixedSizeUnpackedArrayType,
                         SymbolKind::DynamicArrayType, SymbolKind::DPIOpenArrayType,
                         SymbolKind::AssociativeArrayType, SymbolKind::QueueType);
    auto check = [&](bool cycle, bool missing, uint64_t maxDepth) {
        BuiltinReference builtin{RecordDomain::Object, 103};
        auto builtins = std::span(&builtin, 1);
        ArrayTypePayload outer;
        outer.common.kind = *WireEnum<SymbolKind>::encode(kind);
        outer.common.name = StringId{1};
        outer.canonical = localReference(ObjectId{1});
        outer.elementType = localReference(ObjectId{2});
        if (kind == SymbolKind::AssociativeArrayType)
            outer.indexType = {ReferenceTag::Builtin, RecordDomain::Object, 103};
        ArrayTypePayload inner;
        inner.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::PackedArrayType);
        inner.common.name = StringId{1};
        inner.canonical = localReference(ObjectId{2});
        inner.elementType = {ReferenceTag::Builtin, RecordDomain::Object, 103};
        if (cycle || missing)
            inner.elementType = localReference(ObjectId{cycle ? 1u : 99u});
        inner.left = 7;
        inner.bitWidth = 256;
        auto a = encodeArrayTypePayload(outer, builtins);
        auto b = encodeArrayTypePayload(inner, builtins);
        REQUIRE(a);
        REQUIRE(b);
        auto recordKind = getArrayRecordKind(kind);
        auto innerKind = getArrayRecordKind(SymbolKind::PackedArrayType);
        REQUIRE(recordKind);
        REQUIRE(innerKind);
        RecordInput records[]{{*recordKind, 1, *a}, {*innerKind, 2, *b}};
        auto bytes = writeRecordTables(records, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        Compilation compilation;
        auto table = RestoredSymbolTable::create(compilation, *view, builtins);
        REQUIRE(table);
        auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
            return "";
        };
        auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
            return SourceLocation{};
        };
        auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
        auto symbol = [&](const Reference& ref) -> const Symbol* {
            return ref == Reference{ReferenceTag::Builtin, RecordDomain::Object, 103}
                       ? &compilation.getIntType()
                       : nullptr;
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
        auto allocated = allocateSemanticSymbols(compilation, *view, *table, context, limits);
        if (cycle || missing || maxDepth < 2) {
            CHECK_FALSE(allocated);
            CHECK_FALSE(table->allBound());
            return;
        }
        REQUIRE(allocated);
        REQUIRE(table->allBound());
        for (auto id : {1u, 2u})
            REQUIRE(restoreSemanticSymbol(compilation, *view, *table, ObjectId{id}, context));
        auto first = table->getSymbol(ObjectId{1});
        auto second = table->getSymbol(ObjectId{2});
        REQUIRE(first);
        REQUIRE(second);
        CHECK(first->kind == kind);
        auto saved = ArrayTypeSnapshotAccess::capture(compilation, first->as<Type>());
        REQUIRE(saved);
        CHECK(saved->elementType == second);
        CHECK(&second->as<PackedArrayType>().elementType == &compilation.getIntType());
        if (kind == SymbolKind::AssociativeArrayType)
            CHECK(first->as<AssociativeArrayType>().indexType == &compilation.getIntType());
    };
    check(false, false, 2);
    check(false, false, 1);
    check(true, false, 4);
    check(false, true, 4);
}
