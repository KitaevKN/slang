// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/AttributeCodec.h"
#include "../../../source/serialization/CompilationUnitCodec.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/RestoredSymbolTable.h"
#include "../../../source/serialization/SemanticRestore.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Preallocated unit and attribute records restore cyclic context in either order",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("int value = 2 + 3;");
    REQUIRE(tree->diagnostics().empty());
    auto& expression = *tree->root().as<DataDeclarationSyntax>().declarators[0]->initializer->expr;
    std::vector<std::string> strings;
    std::vector<SourceLocation> locations;
    std::vector<byte> unitBytes, attributeBytes;
    {
        Compilation producer;
        auto unit = CompilationUnitSnapshotAccess::allocate(producer, producer.getDefaultLibrary());
        REQUIRE(unit);
        auto attribute = producer.emplace<AttributeSymbol>("calc", expression.sourceRange().start(),
                                                           **unit,
                                                           LookupLocation(*unit, UINT32_MAX),
                                                           expression);
        const AttributeSymbol* attributes[] = {attribute};
        producer.setAttributes(**unit, attributes);
        auto string = [&](std::string_view value) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(value);
            return StringId{strings.size()};
        };
        auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
            locations.push_back(value);
            return LocationId{locations.size()};
        };
        auto syntax = [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
            REQUIRE(&node == &expression);
            return SyntaxId{1};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            if (&value == *unit)
                return localReference(ObjectId{1});
            REQUIRE(&value == attribute);
            return localReference(ObjectId{2});
        };
        auto library = [](const SourceLibrary&) -> nonstd::expected<Reference, std::string> {
            return Reference{ReferenceTag::Local, RecordDomain::Library, 1};
        };
        auto constant = [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
            FAIL("attribute must remain deferred");
            return ValueId{};
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        auto unitPayload = captureCompilationUnit(producer, **unit, context, library);
        REQUIRE(unitPayload);
        auto attributePayload = captureAttribute(producer, *attribute, context, constant);
        REQUIRE(attributePayload);
        unitBytes = *encodeCompilationUnitPayload(*unitPayload);
        attributeBytes = *encodeAttributePayload(*attributePayload);
        CHECK(AttributeSnapshotAccess::capture(*attribute).value == nullptr);
    }
    RecordInput records[] = {{RecordKind::CompilationUnit, 1, unitBytes},
                             {RecordKind::Attribute, 2, attributeBytes}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    for (bool attributeFirst : {false, true}) {
        Compilation destination;
        auto objects = RestoredSymbolTable::create(destination, *view);
        REQUIRE(objects);
        auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
            return strings.at(size_t(id.value - 1));
        };
        auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
            return locations.at(size_t(id.value - 1));
        };
        auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
            return id.value == 1 ? &expression : nullptr;
        };
        auto symbol = [](const Reference&) -> const Symbol* { return nullptr; };
        auto declaredType = [](const Reference&) -> const DeclaredType* { return nullptr; };
        auto boundExpression = [](const Reference&) -> const Expression* { return nullptr; };
        auto statement = [](const Reference&) -> const Statement* { return nullptr; };
        auto timing = [](const Reference&) -> const TimingControl* { return nullptr; };
        auto dimensions = [](const Reference&) -> const VariableDimensions* { return nullptr; };
        auto library = [&](const Reference&) { return &destination.getDefaultLibrary(); };
        auto constant = [](ValueId) -> const ConstantValue* { return nullptr; };
        auto restoredTree = [](const Reference&) -> const SyntaxTree* { return nullptr; };
        SemanticRestoreContext context{string,    location,     syntax,
                                       symbol,    declaredType, boundExpression,
                                       statement, timing,       dimensions,
                                       library,   constant,     restoredTree,
                                       {}};
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{1}, context));
        REQUIRE(allocateSemanticSymbol(destination, *view, *objects, ObjectId{2}, context));
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{2}, context));
        REQUIRE(allocateSemanticSymbol(destination, *view, *objects, ObjectId{1}, context));
        CHECK(objects->allBound());
        auto unit = objects->getSymbol(ObjectId{1})->as_if<CompilationUnitSymbol>();
        auto attribute = objects->getSymbol(ObjectId{2})->as_if<AttributeSymbol>();
        REQUIRE(unit);
        REQUIRE(attribute);
        CHECK(unit->getFirstMember() == nullptr);
        CHECK(AttributeSnapshotAccess::capture(*attribute).expression == nullptr);
        CHECK_FALSE(allocateSemanticSymbol(destination, *view, *objects, ObjectId{1}, context));
        uint64_t first = attributeFirst ? 2 : 1;
        uint64_t second = attributeFirst ? 1 : 2;
        REQUIRE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{first}, context));
        REQUIRE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{second}, context));
        auto restored = AttributeSnapshotAccess::capture(*attribute);
        CHECK(restored.scope == unit);
        CHECK(restored.lookupLocation.getScope() == unit);
        CHECK(uint32_t(restored.lookupLocation.getIndex()) == UINT32_MAX);
        CHECK(restored.expression == &expression);
        CHECK(restored.value == nullptr);
        auto attributes = destination.getAttributes(*unit);
        REQUIRE(attributes.size() == 1);
        CHECK(attributes[0] == attribute);
        CHECK(attribute->getValue().integer() == 5);
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{2}, context));
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{1}, context));
    }
}

TEST_CASE("Preallocated context fixups reject foreign and occupied targets", "[slcu]") {
    Compilation destination, foreign;
    auto unit = CompilationUnitSnapshotAccess::allocate(destination,
                                                        destination.getDefaultLibrary());
    auto other = CompilationUnitSnapshotAccess::allocate(foreign, foreign.getDefaultLibrary());
    auto attribute = AttributeSnapshotAccess::allocate(destination);
    REQUIRE(unit);
    REQUIRE(other);
    REQUIRE(attribute);
    CompilationUnitSnapshot state;
    state.anyMembers = true;
    CHECK_FALSE(CompilationUnitSnapshotAccess::restore(destination, **other, state));
    REQUIRE(CompilationUnitSnapshotAccess::restore(destination, **unit, state));
    CHECK_FALSE(CompilationUnitSnapshotAccess::restore(destination, **unit, state));
    auto tree = SyntaxTree::fromText("int value = 1;");
    AttributeSnapshot attr;
    attr.name = "calc";
    attr.expression = tree->root().as<DataDeclarationSyntax>().declarators[0]->initializer->expr;
    attr.symbol = *other;
    CHECK_FALSE(AttributeSnapshotAccess::restore(destination, **attribute, attr));
    CHECK(AttributeSnapshotAccess::capture(**attribute).expression == nullptr);
    attr.symbol = *unit;
    REQUIRE(AttributeSnapshotAccess::restore(destination, **attribute, attr));
    CHECK_FALSE(AttributeSnapshotAccess::restore(destination, **attribute, attr));
}
