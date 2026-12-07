// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/RestoredSymbolTable.h"
#include "../../../source/serialization/VariableRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Receiving symbol table binds sparse typed identities and exact embedded declarations",
          "[slcu]") {
    VariablePayload variable;
    variable.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    variable.common.name = StringId{1};
    variable.declaredType = ObjectId{UINT64_MAX};
    variable.lifetime = 1;
    DeclaredTypePayload declared;
    declared.parent = localReference(ObjectId{100});
    auto variableBytes = encodeVariablePayload(variable);
    auto declaredBytes = encodeDeclaredTypePayload(declared);
    REQUIRE(variableBytes);
    REQUIRE(declaredBytes);
    RecordInput records[] = {{RecordKind::Variable, 100, *variableBytes},
                             {RecordKind::DeclaredType, UINT64_MAX, *declaredBytes}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    Compilation destination;
    auto table = RestoredSymbolTable::create(destination, *view);
    REQUIRE(table);
    CHECK(table->size() == 2);
    CHECK_FALSE(table->allBound());
    CHECK(table->getSymbol(ObjectId{100}) == nullptr);
    CHECK(table->getDeclaredType(ObjectId{UINT64_MAX}) == nullptr);
    CHECK_FALSE(table->getRecordIndex(ObjectId{0}));
    REQUIRE(table->getRecordIndex(ObjectId{100}));
    CHECK(view->getRecords()[*table->getRecordIndex(ObjectId{100})].id == 100);
    CHECK_FALSE(RestoredSymbolTable::create(destination, *view, {}, 1));
    auto native = destination.emplace<VariableSymbol>("v", SourceLocation{},
                                                      VariableLifetime::Static);
    auto other = destination.emplace<VariableSymbol>("other", SourceLocation{},
                                                     VariableLifetime::Static);
    auto argument = destination.emplace<FormalArgumentSymbol>("a", SourceLocation{},
                                                              ArgumentDirection::In,
                                                              VariableLifetime::Static);
    CHECK_FALSE(table->bind(ObjectId{UINT64_MAX}, *native->getDeclaredType()));
    CHECK_FALSE(table->bind(ObjectId{100}, *argument));
    CHECK_FALSE(table->bind(ObjectId{0}, *native));
    CHECK_FALSE(table->bind(ObjectId{UINT64_MAX}, *native));
    REQUIRE(table->bind(ObjectId{100}, *native));
    REQUIRE(table->bind(ObjectId{100}, *native));
    CHECK_FALSE(table->bind(ObjectId{100}, *other));
    CHECK(table->getSymbol(ObjectId{100}) == native);
    CHECK_FALSE(table->bind(ObjectId{100}, *native->getDeclaredType()));
    CHECK_FALSE(table->bind(ObjectId{UINT64_MAX}, *other->getDeclaredType()));
    REQUIRE(table->bind(ObjectId{UINT64_MAX}, *native->getDeclaredType()));
    REQUIRE(table->bind(ObjectId{UINT64_MAX}, *native->getDeclaredType()));
    CHECK(table->getDeclaredType(ObjectId{UINT64_MAX}) == native->getDeclaredType().get());
    CHECK(table->getDeclaredType(ObjectId{100}) == nullptr);
    CHECK(table->getSymbol(ObjectId{UINT64_MAX}) == nullptr);
    CHECK(table->allBound());
    auto moved = std::move(*table);
    CHECK(moved.allBound());
    CHECK(moved.getSymbol(ObjectId{100}) == native);
}

TEST_CASE("Receiving symbol table rejects native aliasing foreign parents and unowned declarations",
          "[slcu]") {
    VariablePayload first;
    first.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    first.common.name = StringId{1};
    first.lifetime = 1;
    first.declaredType = ObjectId{3};
    auto second = first;
    second.declaredType = ObjectId{4};
    DeclaredTypePayload type1, type2;
    type1.parent = localReference(ObjectId{1});
    type2.parent = localReference(ObjectId{2});
    auto firstBytes = *encodeVariablePayload(first);
    auto secondBytes = *encodeVariablePayload(second);
    auto type1Bytes = *encodeDeclaredTypePayload(type1);
    auto type2Bytes = *encodeDeclaredTypePayload(type2);
    RecordInput records[] = {{RecordKind::Variable, 1, firstBytes},
                             {RecordKind::Variable, 2, secondBytes},
                             {RecordKind::DeclaredType, 3, type1Bytes},
                             {RecordKind::DeclaredType, 4, type2Bytes}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    Compilation destination, foreign;
    auto table = RestoredSymbolTable::create(destination, *view);
    REQUIRE(table);
    auto native = destination.emplace<VariableSymbol>("v", SourceLocation{},
                                                      VariableLifetime::Static);
    REQUIRE(table->bind(ObjectId{1}, *native));
    CHECK_FALSE(table->bind(ObjectId{2}, *native));
    auto scope = foreign.emplace<CompilationUnitSymbol>(foreign, foreign.getDefaultLibrary());
    auto foreignVariable = foreign.emplace<VariableSymbol>("f", SourceLocation{},
                                                           VariableLifetime::Static);
    foreignVariable->setParent(*scope);
    CHECK_FALSE(table->bind(ObjectId{2}, *foreignVariable));
    CHECK(table->getSymbol(ObjectId{2}) == nullptr);
    CHECK_FALSE(table->allBound());
    type1.parent = localReference(ObjectId{99});
    auto badTypeBytes = *encodeDeclaredTypePayload(type1);
    records[2].payload = badTypeBytes;
    auto badImage = writeRecordTables(records, {});
    REQUIRE(badImage);
    auto badView = RecordTableView::read(*badImage);
    REQUIRE(badView);
    CHECK_FALSE(RestoredSymbolTable::create(destination, *badView));
    RecordInput orphan{RecordKind::DeclaredType, 3, badTypeBytes};
    badImage = writeRecordTables(std::span(&orphan, 1), {});
    REQUIRE(badImage);
    badView = RecordTableView::read(*badImage);
    REQUIRE(badView);
    CHECK_FALSE(RestoredSymbolTable::create(destination, *badView));
}
