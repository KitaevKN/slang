// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/AttributeSnapshot.h"
#include "../../../source/serialization/SymbolSnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Attribute snapshot preserves deferred evaluation and cached constants", "[slcu]") {
    auto tree = SyntaxTree::fromText("(* keep, calc = 2 + 3 *) module m; endmodule");
    Compilation destination;
    auto unit = destination.emplace<CompilationUnitSymbol>(destination,
                                                           destination.getDefaultLibrary());
    auto owner = destination.emplace<VariableSymbol>("owner", SourceLocation{},
                                                     VariableLifetime::Static);
    unit->addMember(*owner);
    const AttributeSymbol* deferred = nullptr;
    const AttributeSymbol* constant = nullptr;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto definitions = producer.getDefinitions();
        REQUIRE(definitions.size() == 1);
        auto attributes = producer.getAttributes(*definitions[0]);
        REQUIRE(attributes.size() == 2);
        auto savedConstant = AttributeSnapshotAccess::capture(*attributes[0]);
        auto savedDeferred = AttributeSnapshotAccess::capture(*attributes[1]);
        REQUIRE(savedConstant.value);
        CHECK(savedConstant.expression == nullptr);
        CHECK(savedDeferred.value == nullptr);
        CHECK(savedDeferred.symbol == definitions[0]);
        REQUIRE(savedDeferred.expression);
        // Destination values are supplied by the value graph, not borrowed from producer.
        savedConstant.value = destination.allocConstant(ConstantValue(*savedConstant.value));
        savedDeferred.symbol = owner;
        auto restoredConstant = AttributeSnapshotAccess::restore(destination, savedConstant);
        auto restoredDeferred = AttributeSnapshotAccess::restore(destination, savedDeferred);
        REQUIRE(restoredConstant);
        REQUIRE(restoredDeferred);
        constant = *restoredConstant;
        deferred = *restoredDeferred;
        CHECK(AttributeSnapshotAccess::capture(*attributes[1]).value == nullptr);
        CHECK(AttributeSnapshotAccess::capture(*deferred).value == nullptr);
    }
    CHECK(constant->name == "keep");
    CHECK(deferred->name == "calc");
    CHECK(constant->getValue().integer() == 1);
    CHECK(deferred->getValue().integer() == 5);
    auto evaluated = AttributeSnapshotAccess::capture(*deferred);
    REQUIRE(evaluated.value);
    REQUIRE(evaluated.expression);
    CHECK(evaluated.symbol == owner);
    auto cached = AttributeSnapshotAccess::restore(destination, evaluated);
    REQUIRE(cached);
    CHECK(&(*cached)->getValue() == evaluated.value);
}

TEST_CASE("Attribute snapshot preserves explicit lookup location and rejects invalid state",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("(* calc = 7 *) module m; endmodule");
    Compilation producer;
    producer.addSyntaxTree(tree);
    auto source = producer.getAttributes(*producer.getDefinitions()[0])[0];
    auto snapshot = AttributeSnapshotAccess::capture(*source);
    Compilation destination;
    auto unit = destination.emplace<CompilationUnitSymbol>(destination,
                                                           destination.getDefaultLibrary());
    CHECK_FALSE(AttributeSnapshotAccess::restore(destination, snapshot));
    snapshot.symbol = nullptr;
    snapshot.scope = unit;
    snapshot.lookupLocation = LookupLocation(unit, 42);
    auto restored = AttributeSnapshotAccess::restore(destination, snapshot);
    REQUIRE(restored);
    auto again = AttributeSnapshotAccess::capture(**restored);
    CHECK(again.lookupLocation.getScope() == unit);
    CHECK(uint32_t(again.lookupLocation.getIndex()) == 42);
    CHECK(again.value == nullptr);
    CHECK((*restored)->getValue().integer() == 7);
    snapshot.scope = nullptr;
    CHECK_FALSE(AttributeSnapshotAccess::restore(destination, snapshot));
    snapshot.expression = nullptr;
    CHECK_FALSE(AttributeSnapshotAccess::restore(destination, snapshot));
}

TEST_CASE("Common symbol state restores owned names and attribute links", "[slcu]") {
    Compilation destination;
    auto symbol = destination.emplace<VariableSymbol>("", SourceLocation{},
                                                      VariableLifetime::Static);
    auto constant = destination.allocConstant(ConstantValue(SVInt(32, 9, true)));
    auto attribute = destination.emplace<AttributeSymbol>("saved", SourceLocation{}, *constant);
    {
        Compilation producer;
        auto source = producer.emplace<VariableSymbol>("original", SourceLocation{},
                                                       VariableLifetime::Static);
        auto snapshot = SymbolSnapshotAccess::capture(producer, *source);
        snapshot.attributes = {attribute};
        auto invalid = snapshot;
        invalid.attributes.push_back(nullptr);
        CHECK_FALSE(SymbolSnapshotAccess::restore(destination, *symbol, invalid));
        CHECK(symbol->name.empty());
        REQUIRE(SymbolSnapshotAccess::restore(destination, *symbol, snapshot));
    }
    CHECK(symbol->name == "original");
    auto attributes = destination.getAttributes(*symbol);
    REQUIRE(attributes.size() == 1);
    CHECK(attributes[0] == attribute);
    CHECK(attributes[0]->getValue().integer() == 9);
    CHECK_FALSE(SymbolSnapshotAccess::restore(destination, *symbol,
                                              SymbolSnapshotAccess::capture(destination, *symbol)));
}
