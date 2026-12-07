// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/EnumTypeRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/SemanticRestore.h"
#include "../../../source/serialization/TransparentMemberCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/ast/types/AllTypes.h"

using namespace slang::serialization::detail;

TEST_CASE("Enum type allocation orders immutable bases and transparent wrappers", "[slcu]") {
    auto check = [](bool cycle, bool missing, uint64_t maxDepth) {
        BuiltinReference builtin{RecordDomain::Object, 103};
        auto builtins = std::span(&builtin, 1);
        EnumTypePayload outer;
        outer.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::EnumType);
        outer.common.name = StringId{1};
        outer.canonical = localReference(ObjectId{1});
        outer.baseType = localReference(ObjectId{2});
        outer.systemId = 7;
        outer.bitWidth = 32;
        EnumTypePayload inner = outer;
        inner.canonical = localReference(ObjectId{2});
        inner.baseType = cycle ? localReference(ObjectId{1})
                               : Reference{ReferenceTag::Builtin, RecordDomain::Object, 103};
        if (missing)
            inner.baseType = localReference(ObjectId{99});
        inner.systemId = 8;
        TransparentMemberPayload wrapper;
        wrapper.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TransparentMember);
        wrapper.common.name = StringId{1};
        wrapper.wrapped = localReference(ObjectId{1});
        auto a = encodeEnumTypePayload(outer, builtins);
        auto b = encodeEnumTypePayload(inner, builtins);
        auto c = encodeTransparentMemberPayload(wrapper, builtins);
        REQUIRE(a);
        REQUIRE(b);
        REQUIRE(c);
        RecordInput records[]{{RecordKind::EnumType, 1, *a},
                              {RecordKind::EnumType, 2, *b},
                              {RecordKind::TransparentMember, 3, *c}};
        auto bytes = writeRecordTables(records, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        Compilation compilation;
        auto table = RestoredSymbolTable::create(compilation, *view, builtins);
        REQUIRE(table);
        auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
            return "e";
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
        if (cycle || missing || maxDepth < 3) {
            CHECK_FALSE(allocated);
            CHECK_FALSE(table->allBound());
            return;
        }
        REQUIRE(allocated);
        REQUIRE(table->allBound());
        for (auto id : {1u, 2u, 3u})
            REQUIRE(restoreSemanticSymbol(compilation, *view, *table, ObjectId{id}, context));
        auto first = table->getSymbol(ObjectId{1});
        auto second = table->getSymbol(ObjectId{2});
        REQUIRE(first);
        REQUIRE(second);
        CHECK(&first->as<EnumType>().baseType == second);
        CHECK(&second->as<EnumType>().baseType == &compilation.getIntType());
        CHECK(first->as<EnumType>().systemId == 7);
        CHECK(second->as<EnumType>().systemId == 8);
        CHECK(&table->getSymbol(ObjectId{3})->as<TransparentMemberSymbol>().wrapped == first);
        CHECK(compilation.getNextEnumSystemId() == 1);
    };
    check(false, false, 3);
    check(false, false, 2);
    check(true, false, 3);
    check(false, true, 3);
}
