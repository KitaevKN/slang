// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/AttributeCodec.h"
#include "Test.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Attribute codec restores deferred evaluation and cached identity across compilations",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("(* keep, calc = 2 + 3 *) module m; endmodule");
    Compilation destination;
    auto unit = destination.emplace<CompilationUnitSymbol>(destination,
                                                           destination.getDefaultLibrary());
    auto owner = destination.emplace<VariableSymbol>("owner", SourceLocation{},
                                                     VariableLifetime::Static);
    unit->addMember(*owner);
    std::vector<std::string> strings;
    std::vector<SourceLocation> locations;
    std::vector<const SyntaxNode*> syntaxNodes;
    std::vector<const ConstantValue*> values;
    std::vector<std::vector<byte>> records;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto definition = producer.getDefinitions()[0];
        auto attributes = producer.getAttributes(*definition);
        REQUIRE(attributes.size() == 2);
        auto string = [&](std::string_view value) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(value);
            return StringId{strings.size()};
        };
        auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
            locations.push_back(value);
            return LocationId{locations.size()};
        };
        auto syntax = [&](const SyntaxNode& value) -> nonstd::expected<SyntaxId, std::string> {
            syntaxNodes.push_back(&value);
            return SyntaxId{syntaxNodes.size()};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == definition);
            return Reference{ReferenceTag::Local, RecordDomain::Object, 1};
        };
        auto constant = [&](const ConstantValue& value) -> nonstd::expected<ValueId, std::string> {
            values.push_back(destination.allocConstant(ConstantValue(value)));
            return ValueId{values.size()};
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        for (auto attribute : attributes) {
            auto payload = captureAttribute(producer, *attribute, context, constant);
            REQUIRE(payload);
            auto bytes = encodeAttributePayload(*payload);
            REQUIRE(bytes);
            records.push_back(std::move(*bytes));
        }
        CHECK(values.size() == 1);
        CHECK(AttributeSnapshotAccess::capture(*attributes[1]).value == nullptr);
    }
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        return strings.at(size_t(id.value - 1));
    };
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        return locations.at(size_t(id.value - 1));
    };
    bool badSyntax = false;
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        return badSyntax ? &tree->root() : syntaxNodes.at(size_t(id.value - 1));
    };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref.value == 1 ? owner : nullptr;
    };
    bool missingValue = false;
    auto constant = [&](ValueId id) -> const ConstantValue* {
        return missingValue ? nullptr : values.at(size_t(id.value - 1));
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto keep = decodeAttributePayload(records[0]);
    auto calc = decodeAttributePayload(records[1]);
    REQUIRE(keep);
    REQUIRE(calc);
    auto restoredKeep = restoreAttribute(destination, *keep, context, constant);
    auto restoredCalc = restoreAttribute(destination, *calc, context, constant);
    REQUIRE(restoredKeep);
    REQUIRE(restoredCalc);
    CHECK(&(*restoredKeep)->getValue() == values[0]);
    CHECK((*restoredKeep)->name == "keep");
    CHECK((*restoredCalc)->name == "calc");
    CHECK(AttributeSnapshotAccess::capture(**restoredCalc).value == nullptr);
    CHECK((*restoredCalc)->getValue().integer() == 5);
    missingValue = true;
    CHECK_FALSE(restoreAttribute(destination, *keep, context, constant));
    badSyntax = true;
    CHECK_FALSE(restoreAttribute(destination, *calc, context, constant));
    badSyntax = false;
    auto badScope = *calc;
    badScope.scope = badScope.symbol;
    badScope.symbol = {};
    CHECK_FALSE(restoreAttribute(destination, badScope, context, constant));
    badScope = *calc;
    badScope.lookupScope = badScope.symbol;
    CHECK_FALSE(restoreAttribute(destination, badScope, context, constant));
}
