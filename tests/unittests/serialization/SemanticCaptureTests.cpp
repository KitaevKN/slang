// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/AttributeCodec.h"
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/BuiltinSymbols.h"
#include "../../../source/serialization/ClassPropertyCodec.h"
#include "../../../source/serialization/ClassTypeCodec.h"
#include "../../../source/serialization/ClassTypeGraph.h"
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationUnitCodec.h"
#include "../../../source/serialization/DeclaredTypeCodec.h"
#include "../../../source/serialization/DefinitionRecords.h"
#include "../../../source/serialization/DefinitionRegistryRecords.h"
#include "../../../source/serialization/DefinitionRegistrySnapshot.h"
#include "../../../source/serialization/FormalArgumentCodec.h"
#include "../../../source/serialization/ForwardingTypedefCodec.h"
#include "../../../source/serialization/ForwardingTypedefGraph.h"
#include "../../../source/serialization/ImportRecords.h"
#include "../../../source/serialization/MethodPrototypeCodec.h"
#include "../../../source/serialization/NetCodec.h"
#include "../../../source/serialization/NetTypeCodec.h"
#include "../../../source/serialization/NetTypeGraph.h"
#include "../../../source/serialization/PackageRecords.h"
#include "../../../source/serialization/ParameterSymbolCodec.h"
#include "../../../source/serialization/PortCodec.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/RegistrationRecords.h"
#include "../../../source/serialization/ScopeRecords.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/SemanticCapture.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/StatementBlockCodec.h"
#include "../../../source/serialization/SubroutineCodec.h"
#include "../../../source/serialization/SyntaxTreeGraph.h"
#include "../../../source/serialization/TypeAliasCodec.h"
#include "../../../source/serialization/TypeParameterCodec.h"
#include "../../../source/serialization/VariableRecords.h"
#include "Test.h"

#include "slang/ast/symbols/ClassSymbols.h"
#include "slang/ast/symbols/SubroutineSymbols.h"
#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Registered graph IDs are independent of producer object addresses", "[slcu]") {
    constexpr std::string_view text = R"(
package p; parameter int N = 2; endpackage
package q; import p::*; endpackage
module a; b x(); c y(); endmodule
module b; d x(); endmodule
module c; d x(); endmodule
module d; endmodule
module e; endmodule
module f; endmodule
)";
    SourceManager firstSource, secondSource;
    Compilation first, second;
    first.addSyntaxTree(SyntaxTree::fromText(text, firstSource, "design.sv"));
    second.addSyntaxTree(SyntaxTree::fromText(text, secondSource, "design.sv"));
    auto capture = [](Compilation& compilation, SourceManager& source) {
        auto symbols = BuiltinSymbols::create(compilation);
        REQUIRE(symbols);
        auto types = BuiltinDeclaredTypes::create(*symbols);
        REQUIRE(types);
        std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
        codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
        ObjectTable objects(10000, codes);
        REQUIRE(symbols->bind(objects));
        REQUIRE(types->bind(objects));
        auto graph = captureRegisteredGraph(compilation, source, objects, codes);
        if (!graph)
            FAIL(graph.error());
        std::vector<RecordInput> records;
        for (auto& record : graph->records)
            records.push_back({record.kind, record.id, record.payload});
        auto image = writeRecordTables(records, {});
        REQUIRE(image);
        return std::move(*image);
    };
    auto firstImage = capture(first, firstSource);
    auto secondImage = capture(second, secondSource);
    CHECK(firstImage == secondImage);
    CHECK_FALSE(first.isFinalized());
    CHECK_FALSE(second.isFinalized());
}

TEST_CASE("Registered semantic closure shares syntax source and value records", "[slcu]") {
    std::vector<OwnedRecord> records;
    std::vector<BuiltinReference> codes;
    size_t objectCount = 0;
    SyntaxId dimensionOwner;
    {
        SourceManager source;
        auto tree = SyntaxTree::fromText(R"(
package p;
    parameter int N = 3;
endpackage
module m #(parameter int W = 4) (input logic [W-1:0] a);
    wire [W-1:0] b = a;
endmodule
)",
                                         source, "unit.sv");
        Compilation compilation;
        compilation.addSyntaxTree(tree);
        auto variableTree = SyntaxTree::fromText("int data [2] = '{1, 2};", source, "data.sv");
        compilation.addSyntaxTree(variableTree);
        auto variable = compilation.getCompilationUnits().back()->getFirstMember();
        REQUIRE(variable);
        auto beforeType = DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType());
        REQUIRE(beforeType);
        REQUIRE(beforeType->dimensions);
        CHECK_FALSE(beforeType->type);
        auto constant = compilation.allocConstant(ConstantValue(SVInt(32, 7, true)));
        auto attribute = compilation.emplace<AttributeSymbol>("keep", SourceLocation{}, *constant);
        const AttributeSymbol* attributes[] = {attribute, attribute};
        compilation.setAttributes(*variable, attributes);
        auto registration = CompilationRegistrationSnapshotAccess::capture(compilation);
        auto definitions = DefinitionRegistrySnapshotAccess::capture(compilation);
        REQUIRE(registration);
        REQUIRE(definitions);
        auto builtins = BuiltinSymbols::create(compilation);
        REQUIRE(builtins);
        auto declaredTypes = BuiltinDeclaredTypes::create(*builtins);
        REQUIRE(declaredTypes);
        codes.assign(builtins->getCodes().begin(), builtins->getCodes().end());
        codes.insert(codes.end(), declaredTypes->getCodes().begin(),
                     declaredTypes->getCodes().end());
        ObjectTable objects(10000, codes);
        REQUIRE(builtins->bind(objects));
        REQUIRE(declaredTypes->bind(objects));
        auto captured = captureRegisteredGraph(compilation, source, objects, codes);
        if (!captured)
            FAIL(captured.error());
        objectCount = objects.size();
        CHECK_FALSE(captureRegisteredGraph(compilation, source, objects, codes));
        CHECK(captured->syntaxIds.contains(&tree->root()));
        CHECK(captured->libraryIds.contains(&compilation.getDefaultLibrary()));
        dimensionOwner = captured->syntaxIds.at(
            variableTree->root().as<DataDeclarationSyntax>().declarators[0]);
        records = std::move(captured->records);
        auto after = CompilationRegistrationSnapshotAccess::capture(compilation);
        auto afterDefinitions = DefinitionRegistrySnapshotAccess::capture(compilation);
        REQUIRE(after);
        REQUIRE(afterDefinitions);
        CHECK(after->units == registration->units);
        CHECK(after->trees == registration->trees);
        CHECK(afterDefinitions->ownedDefinitions == definitions->ownedDefinitions);
        CHECK_FALSE(compilation.isFinalized());
        CHECK_FALSE(compilation.isElaborated());
        auto afterType = DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType());
        REQUIRE(afterType);
        CHECK(afterType->type == beforeType->type);
        CHECK(afterType->dimensions == beforeType->dimensions);
        CHECK(afterType->initializerState == beforeType->initializerState);
        CHECK(afterType->initializerSyntax == beforeType->initializerSyntax);
        SourceManager foreign;
        CHECK_FALSE(captureSemanticGraph(compilation, foreign, objects, codes));
        SyntaxGraphLimits limits;
        limits.maxObjects = 0;
        CHECK_FALSE(captureSemanticGraph(compilation, source, objects, codes, limits));
    }
    std::vector<RecordInput> input;
    for (auto& record : records)
        input.push_back({record.kind, record.id, record.payload});
    auto image = writeRecordTables(input, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    CHECK(indexSymbolScopes(*view, codes));
    CHECK(indexDeclaredTypeOwners(*view, codes));
    CHECK(validateDeclaredTypeLinks(*view, codes));
    auto trees = indexSyntaxTrees(*view);
    REQUIRE(trees);
    REQUIRE(trees->size() == 2);
    std::vector<SyntaxId> roots;
    for (auto& tree : *trees)
        roots.push_back(tree.value.root);
    auto syntax = decodeSyntaxGraph(*view, roots);
    REQUIRE(syntax);
    size_t actualObjects = 0;
    bool hasDefinition = false, hasUnit = false, hasPackage = false;
    bool hasDimensions = false, hasAttribute = false;
    bool hasRegistration = false;
    bool hasDefinitionRegistry = false;
    auto values = decodeValueGraph(*view);
    REQUIRE(values);
    for (auto& record : view->getRecords()) {
        actualObjects += record.domain == RecordDomain::Object;
        hasDefinition |= record.kind == uint32_t(RecordKind::Definition);
        hasUnit |= record.kind == uint32_t(RecordKind::CompilationUnit);
        hasPackage |= record.kind == uint32_t(RecordKind::Package);
        if (record.kind == uint32_t(RecordKind::DefinitionRegistry)) {
            const auto index = size_t(&record - view->getRecords().data());
            auto state = decodeDefinitionRegistryPayload(view->getPayload(index), codes);
            REQUIRE(state);
            REQUIRE(state->ownedDefinitions.size() == 1);
            REQUIRE_FALSE(state->names.empty());
            auto target = view->find(RecordDomain::Object, state->ownedDefinitions[0].value);
            REQUIRE(target);
            CHECK(view->getRecords()[*target].kind == uint32_t(RecordKind::Definition));
            for (auto& entry : state->names) {
                CHECK(view->find(RecordDomain::String, entry.name.value));
                CHECK(entry.scope.tag == ReferenceTag::Null);
                CHECK(entry.definitions == state->ownedDefinitions);
            }
            for (auto& entry : state->syntax) {
                CHECK(view->find(RecordDomain::Syntax, entry.syntax.value));
                CHECK(entry.scope.tag == ReferenceTag::Null);
                CHECK(entry.definition == state->ownedDefinitions[0]);
            }
            hasDefinitionRegistry = true;
        }
        if (record.kind == uint32_t(RecordKind::CompilationRegistration)) {
            const auto index = size_t(&record - view->getRecords().data());
            auto state = decodeRegistrationPayload(view->getPayload(index), codes);
            REQUIRE(state);
            REQUIRE(state->units.size() == 2);
            REQUIRE(state->trees.size() == 2);
            REQUIRE(state->packages.size() == 1);
            REQUIRE(state->libraries.size() == 1);
            REQUIRE(state->metadata.size() == 2);
            auto checkKind = [&](ObjectId id, RecordKind kind) {
                auto target = view->find(RecordDomain::Object, id.value);
                REQUIRE(target);
                CHECK(view->getRecords()[*target].kind == uint32_t(kind));
            };
            for (auto id : state->units)
                checkKind(id, RecordKind::CompilationUnit);
            for (auto id : state->trees)
                checkKind(id, RecordKind::SyntaxTree);
            checkKind(state->packages[0], RecordKind::Package);
            CHECK(view->find(RecordDomain::Library, state->libraries[0].value));
            for (auto& metadata : state->metadata) {
                CHECK(view->find(RecordDomain::Syntax, metadata.syntax.value));
                checkKind(ObjectId{metadata.tree.value}, RecordKind::SyntaxTree);
            }
            hasRegistration = true;
        }
        if (record.kind == uint32_t(RecordKind::VariableDimensions)) {
            auto index = view->find(RecordDomain::Object, record.id);
            REQUIRE(index);
            auto dimensions = decodeDimensionPayload(view->getPayload(*index));
            REQUIRE(dimensions);
            CHECK(dimensions->storage == DimensionPayload::Storage::SyntaxField);
            CHECK(dimensions->owner == dimensionOwner);
            hasDimensions = true;
        }
        if (record.kind == uint32_t(RecordKind::Attribute)) {
            auto index = view->find(RecordDomain::Object, record.id);
            REQUIRE(index);
            auto attribute = decodeAttributePayload(view->getPayload(*index), codes);
            REQUIRE(attribute);
            auto constant = values->find(attribute->value);
            REQUIRE(constant);
            CHECK(*constant == ConstantValue(SVInt(32, 7, true)));
            hasAttribute = true;
        }
    }
    CHECK(actualObjects == objectCount);
    CHECK(hasDefinition);
    CHECK(hasUnit);
    CHECK(hasPackage);
    CHECK(hasDimensions);
    CHECK(hasAttribute);
    CHECK(hasRegistration);
    CHECK(hasDefinitionRegistry);
}

TEST_CASE("Semantic capture discovers shared edges through the growing object queue", "[slcu]") {
    Compilation compilation;
    auto builtins = BuiltinSymbols::create(compilation);
    REQUIRE(builtins);
    ObjectTable objects(1000, builtins->getCodes());
    REQUIRE(builtins->bind(objects));
    auto unit = CompilationUnitSnapshotAccess::restore(compilation, compilation.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    auto constant = compilation.allocConstant(ConstantValue(SVInt(32, 7, true)));
    auto attribute = compilation.emplace<AttributeSymbol>("keep", SourceLocation{}, *constant);
    const AttributeSymbol* attributes[] = {attribute, attribute};
    compilation.setAttributes(**unit, attributes);
    auto root = objects.reference(static_cast<const Symbol*>(*unit));
    REQUIRE(root);
    CHECK(root->value == 1);
    std::vector<std::string> strings;
    auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
        auto it = std::ranges::find(strings, text);
        if (it != strings.end())
            return StringId{uint64_t(it - strings.begin()) + 1};
        strings.emplace_back(text);
        return StringId{strings.size()};
    };
    auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
        return LocationId{};
    };
    auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
        return SyntaxId{1};
    };
    auto library = [&](const SourceLibrary& value) -> nonstd::expected<Reference, std::string> {
        CHECK(&value == &compilation.getDefaultLibrary());
        return localReference(LibraryId{1});
    };
    size_t values = 0;
    auto value = [&](const ConstantValue& input) -> nonstd::expected<ValueId, std::string> {
        CHECK(input == *constant);
        values++;
        return ValueId{1};
    };
    auto tree = [](const SyntaxTree& input) -> nonstd::expected<SyntaxTreeState, std::string> {
        auto captured = captureSyntaxTreeGraph(input);
        if (!captured)
            return nonstd::make_unexpected(captured.error());
        return SyntaxTreeState{{captured->tree.root, captured->tree.library,
                                captured->tree.isLibraryUnit},
                               std::move(captured->tree.parser),
                               std::move(captured->preprocessor),
                               std::move(captured->options),
                               std::move(captured->diagnostics)};
    };
    const SyntaxNode* dimensionOwner = nullptr;
    auto anchor = [&](const DimensionList& list)
        -> nonstd::expected<std::optional<SyntaxFieldAnchor>, std::string> {
        return dimensionOwner ? findSyntaxContainer(*dimensionOwner, &list) : std::nullopt;
    };
    SemanticCaptureContext context{string, location, syntax, library,
                                   value,  tree,     anchor, builtins->getCodes()};
    std::vector<OwnedRecord> records;
    for (uint64_t id = 1; id <= objects.size(); id++) {
        auto captured = captureSemanticObject(compilation, objects, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured)
            records.push_back(std::move(record));
    }
    REQUIRE(records.size() == 5);
    CHECK(objects.size() == 2);
    CHECK(records[0].kind == RecordKind::CompilationUnit);
    CHECK(records[0].id == 1);
    CHECK(records[1].kind == RecordKind::ScopeState);
    CHECK(records[1].id == 0);
    for (size_t index : {size_t(2), size_t(4)}) {
        CHECK(records[index].kind == RecordKind::SymbolScope);
        CHECK(records[index].id == 0);
        auto attachment = decodeSymbolScopePayload(records[index].payload, builtins->getCodes());
        REQUIRE(attachment);
        CHECK(attachment->owner == ObjectId{index / 2});
        CHECK(attachment->parent.tag == ReferenceTag::Null);
    }
    CHECK(records[3].kind == RecordKind::Attribute);
    CHECK(records[3].id == 2);
    auto unitPayload = decodeCompilationUnitPayload(records[0].payload, builtins->getCodes());
    REQUIRE(unitPayload);
    REQUIRE(unitPayload->common.attributes.size() == 2);
    CHECK(unitPayload->common.attributes[0] == localReference(ObjectId{2}));
    CHECK(unitPayload->common.attributes[1] == localReference(ObjectId{2}));
    auto scope = decodeScopePayload(records[1].payload, builtins->getCodes());
    REQUIRE(scope);
    CHECK(scope->owner == *root);
    CHECK(values == 1);
    CHECK_FALSE(captureSemanticObject(compilation, objects, ObjectId{999}, context));
    SyntaxGraphLimits limits;
    limits.maxBytes = 0;
    CHECK_FALSE(captureSemanticObject(compilation, objects, ObjectId{1}, context, limits));

    // A scalar outside the builtin catalogue has no local codec; it must not
    // disappear from an image or be silently substituted with a builtin.
    ScalarType unregisteredScalar(ScalarType::Bit);
    auto unknown = objects.reference(static_cast<const Symbol*>(&unregisteredScalar));
    REQUIRE(unknown);
    REQUIRE(unknown->tag == ReferenceTag::Local);
    auto failed = captureSemanticObject(compilation, objects, ObjectId{unknown->value}, context);
    REQUIRE_FALSE(failed);
    CHECK(failed.error().find("unsupported semantic symbol kind") != std::string::npos);

    auto syntaxTree = SyntaxTree::fromText("module m; endmodule");
    auto treeRef = objects.reference(syntaxTree.get());
    REQUIRE(treeRef);
    auto treeRecords = captureSemanticObject(compilation, objects, ObjectId{treeRef->value},
                                             context);
    REQUIRE(treeRecords);
    REQUIRE(treeRecords->size() == 5);
    CHECK(treeRecords->front().kind == RecordKind::SyntaxTree);
    CHECK(treeRecords->front().id == treeRef->value);
    for (size_t i = 1; i < treeRecords->size(); i++) {
        auto& record = (*treeRecords)[i];
        auto state = decodeTreeState(record.kind, record.payload);
        REQUIRE(state);
        CHECK(state->owner.value == treeRef->value);
    }
    compilation.addSyntaxTree(syntaxTree);
    auto definitions = compilation.getDefinitions();
    REQUIRE(definitions.size() == 1);
    auto definitionRef = objects.reference(definitions[0]);
    REQUIRE(definitionRef);
    auto definitionRecords = captureSemanticObject(compilation, objects,
                                                   ObjectId{definitionRef->value}, context);
    REQUIRE(definitionRecords);
    REQUIRE(definitionRecords->size() == 2);
    CHECK(definitionRecords->front().kind == RecordKind::Definition);
    auto definition = decodeDefinitionPayload(definitionRecords->front().payload,
                                              builtins->getCodes());
    REQUIRE(definition);
    CHECK(definition->syntaxTree == *treeRef);
    CHECK(definition->defaultNetType.tag == ReferenceTag::Builtin);

    auto variableTree = SyntaxTree::fromText("int data [2] = '{1, 2};");
    dimensionOwner = variableTree->root().as<DataDeclarationSyntax>().declarators[0];
    compilation.addSyntaxTree(variableTree);
    auto variable = compilation.getCompilationUnits().back()->getFirstMember();
    REQUIRE(variable);
    auto variableRef = objects.reference(variable);
    REQUIRE(variableRef);
    auto variableRecords = captureSemanticObject(compilation, objects, ObjectId{variableRef->value},
                                                 context);
    REQUIRE(variableRecords);
    REQUIRE(variableRecords->size() == 2);
    CHECK(variableRecords->front().kind == RecordKind::Variable);
    auto variablePayload = decodeVariablePayload(variableRecords->front().payload);
    REQUIRE(variablePayload);
    auto type = variable->getDeclaredType();
    REQUIRE(type);
    auto typeRef = objects.reference(type);
    REQUIRE(typeRef);
    CHECK(variablePayload->declaredType.value == typeRef->value);
    REQUIRE(variableRecords->back().kind == RecordKind::SymbolScope);
    auto variableScope = decodeSymbolScopePayload(variableRecords->back().payload,
                                                  builtins->getCodes());
    REQUIRE(variableScope);
    CHECK(variableScope->owner.value == variableRef->value);
    auto unitRef = objects.reference(
        static_cast<const Symbol*>(compilation.getCompilationUnits().back()));
    REQUIRE(unitRef);
    CHECK(variableScope->parent == *unitRef);
    CHECK(variableScope->index == uint32_t(variable->getIndex()));
    auto typeRecords = captureSemanticObject(compilation, objects, ObjectId{typeRef->value},
                                             context);
    REQUIRE(typeRecords);
    REQUIRE(typeRecords->size() == 1);
    CHECK(typeRecords->front().kind == RecordKind::DeclaredType);
    auto typePayload = decodeDeclaredTypePayload(typeRecords->front().payload,
                                                 builtins->getCodes());
    REQUIRE(typePayload);
    CHECK(typePayload->type.tag == ReferenceTag::Null);
    CHECK(typePayload->initializer.tag == ReferenceTag::Null);
    auto snapshot = DeclaredTypeSnapshotAccess::capture(*type);
    REQUIRE(snapshot);
    CHECK(snapshot->type == nullptr);
    REQUIRE(snapshot->dimensions);
    auto dimensionRecords = captureSemanticObject(compilation, objects,
                                                  ObjectId{typePayload->dimensions.value}, context);
    REQUIRE(dimensionRecords);
    REQUIRE(dimensionRecords->size() == 1);
    CHECK(dimensionRecords->front().kind == RecordKind::VariableDimensions);
    auto dimension = decodeDimensionPayload(dimensionRecords->front().payload);
    REQUIRE(dimension);
    CHECK(dimension->storage == DimensionPayload::Storage::SyntaxField);
    CHECK(dimension->elements.empty());
    // Walk the complete local semantic closure of this real, registered unit,
    // including its implicit std import, without forcing the variable's type.
    ObjectTable closure(1000, builtins->getCodes());
    REQUIRE(builtins->bind(closure));
    REQUIRE(
        closure.reference(static_cast<const Symbol*>(compilation.getCompilationUnits().back())));
    std::vector<OwnedRecord> closureRecords;
    size_t units = 0, variables = 0, imports = 0, declaredTypes = 0;
    for (uint64_t id = 1; id <= closure.size(); id++) {
        auto captured = captureSemanticObject(compilation, closure, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            closureRecords.push_back(record);
            units += record.kind == RecordKind::CompilationUnit;
            variables += record.kind == RecordKind::Variable;
            declaredTypes += record.kind == RecordKind::DeclaredType;
            if (record.kind == RecordKind::PackageImport) {
                imports++;
                auto imported = decodeImportPayload(record.payload, builtins->getCodes());
                REQUIRE(imported);
                CHECK(imported->initialized);
                CHECK(imported->package.tag == ReferenceTag::Builtin);
            }
        }
    }
    CHECK(units == 1);
    CHECK(variables == 1);
    CHECK(imports == 1);
    CHECK(declaredTypes == 1);
    std::vector<RecordInput> closureInputs;
    for (auto& record : closureRecords)
        closureInputs.push_back({record.kind, record.id, record.payload});
    auto closureImage = writeRecordTables(closureInputs, {});
    REQUIRE(closureImage);
    auto closureView = RecordTableView::read(*closureImage);
    REQUIRE(closureView);
    auto attachments = indexSymbolScopes(*closureView, builtins->getCodes());
    REQUIRE(attachments);
    CHECK(attachments->size() == units + variables + imports);
    CHECK(DeclaredTypeSnapshotAccess::capture(*type)->type == nullptr);
    auto packageTree = SyntaxTree::fromText(
        "package exported; import std::*; export std::process; endpackage");
    REQUIRE(packageTree->diagnostics().empty());
    compilation.addSyntaxTree(packageTree);
    ObjectTable packageClosure(1000, builtins->getCodes());
    REQUIRE(builtins->bind(packageClosure));
    REQUIRE(packageClosure.reference(
        static_cast<const Symbol*>(compilation.getCompilationUnits().back())));
    size_t packages = 0;
    for (uint64_t id = 1; id <= packageClosure.size(); id++) {
        auto captured = captureSemanticObject(compilation, packageClosure, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            if (record.kind == RecordKind::Package) {
                packages++;
                auto payload = decodePackagePayload(record.payload, builtins->getCodes());
                REQUIRE(payload);
                REQUIRE(payload->exports);
                CHECK_FALSE(payload->exports->resolved);
                CHECK(payload->defaultNetType.tag == ReferenceTag::Builtin);
            }
        }
    }
    CHECK(packages == 1);

    auto parameterTree = SyntaxTree::fromText("parameter int size = 7;");
    REQUIRE(parameterTree->diagnostics().empty());
    dimensionOwner = parameterTree->root()
                         .as<ParameterDeclarationStatementSyntax>()
                         .parameter->as<ParameterDeclarationSyntax>()
                         .declarators[0];
    compilation.addSyntaxTree(parameterTree);
    ObjectTable parameterClosure(1000, builtins->getCodes());
    REQUIRE(builtins->bind(parameterClosure));
    REQUIRE(parameterClosure.reference(
        static_cast<const Symbol*>(compilation.getCompilationUnits().back())));
    size_t parameters = 0;
    for (uint64_t id = 1; id <= parameterClosure.size(); id++) {
        auto captured = captureSemanticObject(compilation, parameterClosure, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            if (record.kind != RecordKind::ParameterSymbol)
                continue;
            parameters++;
            auto payload = decodeParameterSymbolPayload(record.payload, builtins->getCodes());
            REQUIRE(payload);
            CHECK(payload->value.value == 0);
            auto parameter = compilation.getCompilationUnits().back()->getFirstMember();
            REQUIRE(parameter);
            auto expectedType = parameterClosure.reference(parameter->getDeclaredType());
            REQUIRE(expectedType);
            CHECK(payload->declaredType.value == expectedType->value);
            CHECK(ParameterSymbolSnapshotAccess::capture(compilation,
                                                         parameter->as<ParameterSymbol>())
                      ->value == nullptr);
        }
    }
    CHECK(parameters == 1);

    auto aliasTree = SyntaxTree::fromText("typedef int item_t;");
    REQUIRE(aliasTree->diagnostics().empty());
    dimensionOwner = &aliasTree->root();
    compilation.addSyntaxTree(aliasTree);
    ObjectTable aliasClosure(1000, builtins->getCodes());
    REQUIRE(builtins->bind(aliasClosure));
    REQUIRE(aliasClosure.reference(
        static_cast<const Symbol*>(compilation.getCompilationUnits().back())));
    size_t aliases = 0;
    for (uint64_t id = 1; id <= aliasClosure.size(); id++) {
        auto captured = captureSemanticObject(compilation, aliasClosure, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            if (record.kind != RecordKind::TypeAlias)
                continue;
            aliases++;
            auto payload = decodeTypeAliasPayload(record.payload, builtins->getCodes());
            REQUIRE(payload);
            CHECK(payload->canonical.tag == ReferenceTag::Null);
            auto alias = compilation.getCompilationUnits().back()->getFirstMember();
            REQUIRE(alias);
            auto expectedType = aliasClosure.reference(alias->getDeclaredType());
            REQUIRE(expectedType);
            CHECK(payload->targetType.value == expectedType->value);
            CHECK(TypeSnapshotAccess::capture(compilation, alias->as<TypeAliasType>())->canonical ==
                  nullptr);
        }
    }
    CHECK(aliases == 1);

    auto typeParameterTree = SyntaxTree::fromText("parameter type T = int;");
    REQUIRE(typeParameterTree->diagnostics().empty());
    compilation.addSyntaxTree(typeParameterTree);
    ObjectTable typeParameterClosure(1000, builtins->getCodes());
    REQUIRE(builtins->bind(typeParameterClosure));
    REQUIRE(typeParameterClosure.reference(
        static_cast<const Symbol*>(compilation.getCompilationUnits().back())));
    std::vector<OwnedRecord> typeParameterRecords;
    size_t typeParameters = 0;
    aliases = 0;
    for (uint64_t id = 1; id <= typeParameterClosure.size(); id++) {
        auto captured = captureSemanticObject(compilation, typeParameterClosure, ObjectId{id},
                                              context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            typeParameterRecords.push_back(record);
            if (record.kind == RecordKind::TypeAlias)
                aliases++;
            if (record.kind != RecordKind::TypeParameter)
                continue;
            typeParameters++;
            auto payload = decodeTypeParameterPayload(record.payload);
            REQUIRE(payload);
            auto parameter = compilation.getCompilationUnits().back()->getFirstMember();
            REQUIRE(parameter);
            auto& native = parameter->as<TypeParameterSymbol>();
            CHECK(payload->targetType.value ==
                  typeParameterClosure.reference(&native.targetType)->value);
            CHECK(
                payload->typeAlias.value ==
                typeParameterClosure.reference(static_cast<const Symbol*>(&native.getTypeAlias()))
                    ->value);
        }
    }
    std::vector<RecordInput> typeParameterInputs;
    for (auto& record : typeParameterRecords)
        typeParameterInputs.push_back({record.kind, record.id, record.payload});
    auto typeParameterImage = writeRecordTables(typeParameterInputs, {});
    REQUIRE(typeParameterImage);
    auto typeParameterView = RecordTableView::read(*typeParameterImage);
    REQUIRE(typeParameterView);
    auto typeOwners = indexDeclaredTypeOwners(*typeParameterView, builtins->getCodes());
    REQUIRE(typeOwners);
    CHECK(typeOwners->size() == 2);
    CHECK(indexSymbolScopes(*typeParameterView, builtins->getCodes()));
    CHECK(typeParameters == 1);
    CHECK(aliases == 1);

    auto forwardTree = SyntaxTree::fromText(
        "typedef struct T; typedef struct T; typedef struct { int x; } T;");
    REQUIRE(forwardTree->diagnostics().empty());
    compilation.addSyntaxTree(forwardTree);
    ObjectTable forwardClosure(1000, builtins->getCodes());
    REQUIRE(builtins->bind(forwardClosure));
    REQUIRE(forwardClosure.reference(
        static_cast<const Symbol*>(compilation.getCompilationUnits().back())));
    std::vector<OwnedRecord> forwardRecords;
    size_t forwards = 0;
    size_t successors = 0;
    size_t heads = 0;
    for (uint64_t id = 1; id <= forwardClosure.size(); id++) {
        auto captured = captureSemanticObject(compilation, forwardClosure, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            forwardRecords.push_back(record);
            if (record.kind == RecordKind::ForwardingTypedef) {
                forwards++;
                auto payload = decodeForwardingTypedefPayload(record.payload);
                REQUIRE(payload);
                if (payload->next.tag != ReferenceTag::Null)
                    successors++;
            }
            if (record.kind == RecordKind::TypeAlias) {
                auto payload = decodeTypeAliasPayload(record.payload, builtins->getCodes());
                REQUIRE(payload);
                CHECK(payload->canonical.tag == ReferenceTag::Null);
                if (payload->firstForward.tag != ReferenceTag::Null)
                    heads++;
            }
        }
    }
    std::vector<RecordInput> forwardInputs;
    for (auto& record : forwardRecords)
        forwardInputs.push_back({record.kind, record.id, record.payload});
    auto forwardImage = writeRecordTables(forwardInputs, {});
    REQUIRE(forwardImage);
    auto forwardView = RecordTableView::read(*forwardImage);
    REQUIRE(forwardView);
    CHECK(validateForwardingTypedefLinks(*forwardView, builtins->getCodes()));
    CHECK(indexSymbolScopes(*forwardView, builtins->getCodes()));
    CHECK(forwards == 2);
    CHECK(successors == 1);
    CHECK(heads == 1);

    auto netTree = SyntaxTree::fromText("wire vectored [3:0] #2 signal;");
    REQUIRE(netTree->diagnostics().empty());
    dimensionOwner = netTree->root().as<NetDeclarationSyntax>().declarators[0];
    compilation.addSyntaxTree(netTree);
    ObjectTable netClosure(1000, builtins->getCodes());
    REQUIRE(builtins->bind(netClosure));
    REQUIRE(
        netClosure.reference(static_cast<const Symbol*>(compilation.getCompilationUnits().back())));
    std::vector<OwnedRecord> netRecords;
    size_t nets = 0;
    for (uint64_t id = 1; id <= netClosure.size(); id++) {
        auto captured = captureSemanticObject(compilation, netClosure, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            netRecords.push_back(record);
            if (record.kind != RecordKind::Net)
                continue;
            nets++;
            auto payload = decodeNetPayload(record.payload, builtins->getCodes());
            REQUIRE(payload);
            CHECK_FALSE(payload->delayInitialized);
            CHECK(payload->delay.tag == ReferenceTag::Null);
            CHECK(payload->netType.tag == ReferenceTag::Builtin);
            auto member = compilation.getCompilationUnits().back()->getFirstMember();
            REQUIRE(member);
            auto native = NetSnapshotAccess::capture(compilation, member->as<NetSymbol>());
            REQUIRE(native);
            CHECK_FALSE(native->delay.has_value());
        }
    }
    std::vector<RecordInput> netInputs;
    for (auto& record : netRecords)
        netInputs.push_back({record.kind, record.id, record.payload});
    auto netImage = writeRecordTables(netInputs, {});
    REQUIRE(netImage);
    auto netView = RecordTableView::read(*netImage);
    REQUIRE(netView);
    auto netOwners = indexDeclaredTypeOwners(*netView, builtins->getCodes());
    REQUIRE(netOwners);
    CHECK(netOwners->size() == 1);
    CHECK(indexSymbolScopes(*netView, builtins->getCodes()));
    CHECK(nets == 1);

    auto netTypeTree = SyntaxTree::fromText("nettype int data; nettype data alias_t;");
    REQUIRE(netTypeTree->diagnostics().empty());
    compilation.addSyntaxTree(netTypeTree);
    ObjectTable netTypeClosure(1000, builtins->getCodes());
    REQUIRE(builtins->bind(netTypeClosure));
    REQUIRE(netTypeClosure.reference(
        static_cast<const Symbol*>(compilation.getCompilationUnits().back())));
    std::vector<OwnedRecord> netTypeRecords;
    size_t netTypes = 0;
    for (uint64_t id = 1; id <= netTypeClosure.size(); id++) {
        auto captured = captureSemanticObject(compilation, netTypeClosure, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            netTypeRecords.push_back(record);
            if (record.kind != RecordKind::NetType)
                continue;
            netTypes++;
            auto payload = decodeNetTypePayload(record.payload, builtins->getCodes());
            REQUIRE(payload);
            CHECK_FALSE(payload->resolverInitialized);
            CHECK_FALSE(payload->aliasInitialized);
        }
    }
    std::vector<RecordInput> netTypeInputs;
    for (auto& record : netTypeRecords)
        netTypeInputs.push_back({record.kind, record.id, record.payload});
    auto netTypeImage = writeRecordTables(netTypeInputs, {});
    REQUIRE(netTypeImage);
    auto netTypeView = RecordTableView::read(*netTypeImage);
    REQUIRE(netTypeView);
    auto netTypeOwners = indexDeclaredTypeOwners(*netTypeView, builtins->getCodes());
    REQUIRE(netTypeOwners);
    CHECK(netTypeOwners->size() == 2);
    CHECK(validateNetTypeAliases(*netTypeView, builtins->getCodes()));
    CHECK(indexSymbolScopes(*netTypeView, builtins->getCodes()));
    CHECK(netTypes == 2);
    auto argumentTree = SyntaxTree::fromText("function int f(input int count = 7); endfunction");
    REQUIRE(argumentTree->diagnostics().empty());
    compilation.addSyntaxTree(argumentTree);
    auto function = compilation.getCompilationUnits().back()->getFirstMember();
    REQUIRE(function);
    REQUIRE(function->kind == SymbolKind::Subroutine);
    auto argument = function->as<SubroutineSymbol>().getFirstMember();
    REQUIRE(argument);
    REQUIRE(argument->kind == SymbolKind::FormalArgument);
    ObjectTable argumentObjects(1000, builtins->getCodes());
    REQUIRE(builtins->bind(argumentObjects));
    auto argumentId = argumentObjects.reference(argument);
    REQUIRE(argumentId);
    auto argumentRecords = captureSemanticObject(compilation, argumentObjects,
                                                 ObjectId{argumentId->value}, context);
    REQUIRE(argumentRecords);
    REQUIRE(argumentRecords->size() == 2);
    CHECK(argumentRecords->front().kind == RecordKind::FormalArgument);
    auto argumentPayload = decodeFormalArgumentPayload(argumentRecords->front().payload);
    REQUIRE(argumentPayload);
    CHECK(argumentPayload->defaultSyntax.value != 0);
    CHECK(argumentPayload->defaultValue.tag == ReferenceTag::Null);
    auto argumentType = captureSemanticObject(compilation, argumentObjects,
                                              argumentPayload->declaredType, context);
    REQUIRE(argumentType);
    REQUIRE(argumentType->size() == 1);
    auto declaredArgument = decodeDeclaredTypePayload(argumentType->front().payload);
    REQUIRE(declaredArgument);
    CHECK(declaredArgument->parent == *argumentId);
    CHECK(declaredArgument->type.tag == ReferenceTag::Null);
    auto rawArgument = FormalArgumentSnapshotAccess::capture(compilation,
                                                             argument->as<FormalArgumentSymbol>());
    REQUIRE(rawArgument);
    CHECK(rawArgument->defaultValue == nullptr);
    // Walk the complete semantic closure of this simple early function.
    auto queuedFunction = argumentObjects.reference(function);
    REQUIRE(queuedFunction);
    CHECK(queuedFunction->tag == ReferenceTag::Local);
    std::vector<OwnedRecord> functionRecords;
    size_t functions = 0;
    for (uint64_t id = 1; id <= argumentObjects.size(); id++) {
        auto captured = captureSemanticObject(compilation, argumentObjects, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            functionRecords.push_back(record);
            if (record.kind == RecordKind::Subroutine) {
                functions++;
                auto payload = decodeSubroutinePayload(record.payload, builtins->getCodes());
                REQUIRE(payload);
                CHECK(payload->arguments == std::vector<Reference>{*argumentId});
                CHECK(payload->returnVariable.tag == ReferenceTag::Local);
                CHECK(payload->body.tag == ReferenceTag::Null);
                CHECK_FALSE(payload->hasOutputArguments.has_value());
                CHECK(payload->blocks.empty());
            }
        }
    }
    CHECK(functions == 1);
    std::vector<RecordInput> functionInputs;
    for (auto& record : functionRecords)
        functionInputs.push_back({record.kind, record.id, record.payload});
    auto functionImage = writeRecordTables(functionInputs, {});
    REQUIRE(functionImage);
    auto functionView = RecordTableView::read(*functionImage);
    REQUIRE(functionView);
    auto functionOwners = indexDeclaredTypeOwners(*functionView, builtins->getCodes());
    REQUIRE(functionOwners);
    CHECK(functionOwners->size() == 3);
    CHECK(indexSymbolScopes(*functionView, builtins->getCodes()));
    CHECK(validateDeclaredTypeLinks(*functionView, builtins->getCodes()));
    CHECK(SubroutineSnapshotAccess::capture(compilation, function->as<SubroutineSymbol>())->body ==
          nullptr);
    auto blockTree = SyntaxTree::fromText("function void g; int values[2]; begin : outer foreach "
                                          "(values[i]) begin : inner ; end end endfunction");
    REQUIRE(blockTree->diagnostics().empty());
    compilation.addSyntaxTree(blockTree);
    auto blockFunction = compilation.getCompilationUnits().back()->getFirstMember();
    REQUIRE(blockFunction);
    auto blockFunctionState =
        SubroutineSnapshotAccess::capture(compilation, blockFunction->as<SubroutineSymbol>());
    REQUIRE(blockFunctionState);
    REQUIRE(blockFunctionState->blocks.size() == 1);
    auto outerBlock = StatementBlockSnapshotAccess::capture(compilation,
                                                            *blockFunctionState->blocks[0]);
    REQUIRE(outerBlock);
    REQUIRE(outerBlock->blocks.size() == 1);
    auto foreachBlock = outerBlock->blocks[0];
    REQUIRE(foreachBlock->getSyntax()->kind == SyntaxKind::ForeachLoopStatement);
    CHECK(ScopeSnapshotAccess::capture(*foreachBlock).needsElaboration);
    CHECK_FALSE(foreachBlock->getUnelaboratedNameMap().contains("i"));
    ObjectTable blockObjects(1000, builtins->getCodes());
    REQUIRE(builtins->bind(blockObjects));
    REQUIRE(blockObjects.reference(
        static_cast<const Symbol*>(compilation.getCompilationUnits().back())));
    std::vector<OwnedRecord> blockRecords;
    size_t blockCount = 0;
    for (uint64_t id = 1; id <= blockObjects.size(); id++) {
        auto captured = captureSemanticObject(compilation, blockObjects, ObjectId{id}, context);
        REQUIRE(captured);
        for (auto& record : *captured) {
            blockRecords.push_back(record);
            if (record.kind == RecordKind::StatementBlock) {
                blockCount++;
                auto payload = decodeStatementBlockPayload(record.payload, builtins->getCodes());
                REQUIRE(payload);
                CHECK(payload->statement.tag == ReferenceTag::Null);
            }
        }
    }
    CHECK(blockCount == 3);
    std::vector<RecordInput> blockInputs;
    for (auto& record : blockRecords)
        blockInputs.push_back({record.kind, record.id, record.payload});
    auto blockImage = writeRecordTables(blockInputs, {});
    REQUIRE(blockImage);
    auto blockView = RecordTableView::read(*blockImage);
    REQUIRE(blockView);
    CHECK(indexSymbolScopes(*blockView, builtins->getCodes()));
    CHECK(indexDeclaredTypeOwners(*blockView, builtins->getCodes()));
    CHECK(validateDeclaredTypeLinks(*blockView, builtins->getCodes()));
    CHECK(ScopeSnapshotAccess::capture(*foreachBlock).needsElaboration);
    CHECK_FALSE(foreachBlock->getUnelaboratedNameMap().contains("i"));
    CHECK(foreachBlock->tryGetStatement() == nullptr);
    auto prototypeTree = SyntaxTree::fromText("virtual class C; randc protected int count = 7; "
                                              "pure virtual task f(input int value); endclass");
    REQUIRE(prototypeTree->diagnostics().empty());
    compilation.addSyntaxTree(prototypeTree);
    auto classSymbol = compilation.getCompilationUnits().back()->getFirstMember();
    REQUIRE(classSymbol);
    auto& classScope = classSymbol->as<Scope>();
    auto prototypeSymbol = classScope.getUnelaboratedNameMap().at("f");
    REQUIRE(prototypeSymbol->kind == SymbolKind::MethodPrototype);
    ObjectTable prototypeObjects(1000, builtins->getCodes());
    REQUIRE(builtins->bind(prototypeObjects));
    auto prototypeId = prototypeObjects.reference(prototypeSymbol);
    REQUIRE(prototypeId);
    auto prototypeRecords = captureSemanticObject(compilation, prototypeObjects,
                                                  ObjectId{prototypeId->value}, context);
    REQUIRE(prototypeRecords);
    REQUIRE(prototypeRecords->size() == 3);
    CHECK(prototypeRecords->front().kind == RecordKind::MethodPrototype);
    auto prototypePayload = decodeMethodPrototypePayload(prototypeRecords->front().payload,
                                                         builtins->getCodes());
    REQUIRE(prototypePayload);
    CHECK_FALSE(prototypePayload->subroutineInitialized);
    CHECK_FALSE(prototypePayload->needsMatchCheck);
    CHECK(prototypePayload->arguments.size() == 1);
    auto prototypeType = captureSemanticObject(compilation, prototypeObjects,
                                               prototypePayload->declaredType, context);
    REQUIRE(prototypeType);
    auto prototypeDeclaration = decodeDeclaredTypePayload(prototypeType->front().payload,
                                                          builtins->getCodes());
    REQUIRE(prototypeDeclaration);
    CHECK(prototypeDeclaration->parent == *prototypeId);
    auto prototypeState = MethodPrototypeSnapshotAccess::capture(
        compilation, prototypeSymbol->as<MethodPrototypeSymbol>());
    REQUIRE(prototypeState);
    CHECK_FALSE(prototypeState->subroutine.has_value());
    auto propertySymbol = classScope.getUnelaboratedNameMap().at("count");
    REQUIRE(propertySymbol->kind == SymbolKind::ClassProperty);
    auto propertyId = prototypeObjects.reference(propertySymbol);
    REQUIRE(propertyId);
    auto propertyRecords = captureSemanticObject(compilation, prototypeObjects,
                                                 ObjectId{propertyId->value}, context);
    REQUIRE(propertyRecords);
    REQUIRE(propertyRecords->size() == 2);
    CHECK(propertyRecords->front().kind == RecordKind::ClassProperty);
    auto propertyPayload = decodeClassPropertyPayload(propertyRecords->front().payload);
    REQUIRE(propertyPayload);
    CHECK(propertyPayload->visibility == 2);
    CHECK(propertyPayload->randMode == 3);
    auto propertyType = captureSemanticObject(compilation, prototypeObjects,
                                              propertyPayload->declaredType, context);
    REQUIRE(propertyType);
    auto propertyDeclaration = decodeDeclaredTypePayload(propertyType->front().payload);
    REQUIRE(propertyDeclaration);
    CHECK(propertyDeclaration->parent == *propertyId);
    CHECK(propertyDeclaration->type.tag == ReferenceTag::Null);
    CHECK(propertyDeclaration->initializer.tag == ReferenceTag::Null);
    // Walk the class, its built-in methods and its hidden this variable without rebuilding them.
    auto classId = prototypeObjects.reference(classSymbol);
    REQUIRE(classId);
    CHECK(classId->tag == ReferenceTag::Local);
    std::vector<OwnedRecord> classRecords;
    size_t classes = 0;
    for (uint64_t id = 1; id <= prototypeObjects.size(); id++) {
        auto captured = captureSemanticObject(compilation, prototypeObjects, ObjectId{id}, context);
        INFO("class closure object " << id);
        INFO((captured ? "captured" : captured.error()));
        REQUIRE(captured);
        for (auto& record : *captured) {
            classRecords.push_back(record);
            if (record.kind == RecordKind::ClassType) {
                classes++;
                auto payload = decodeClassTypePayload(record.payload, builtins->getCodes());
                REQUIRE(payload);
                CHECK(payload->canonical == *classId);
                CHECK(payload->thisVar.tag == ReferenceTag::Local);
                CHECK(payload->baseClass.tag == ReferenceTag::Null);
                CHECK(payload->headerIndex == 1);
                CHECK(payload->flags == 1);
            }
        }
    }
    CHECK(classes == 1);
    std::vector<RecordInput> classInputs;
    for (auto& record : classRecords)
        classInputs.push_back({record.kind, record.id, record.payload});
    auto classImage = writeRecordTables(classInputs, {});
    REQUIRE(classImage);
    auto classView = RecordTableView::read(*classImage);
    REQUIRE(classView);
    CHECK(validateClassTypeLinks(*classView, builtins->getCodes()));
    CHECK(indexSymbolScopes(*classView, builtins->getCodes()));
    CHECK(indexDeclaredTypeOwners(*classView, builtins->getCodes()));
    CHECK(validateDeclaredTypeLinks(*classView, builtins->getCodes()));
    CHECK_FALSE(MethodPrototypeSnapshotAccess::capture(compilation,
                                                       prototypeSymbol->as<MethodPrototypeSymbol>())
                    ->subroutine.has_value());
    // A cached port and its value backreference form a real native identity cycle.
    auto portUnit = CompilationUnitSnapshotAccess::restore(compilation,
                                                           compilation.getDefaultLibrary(), {});
    REQUIRE(portUnit);
    auto portValue = compilation.emplace<VariableSymbol>("signal", SourceLocation{},
                                                         VariableLifetime::Static);
    portValue->getDeclaredType()->setType(compilation.getIntType());
    (*portUnit)->addMember(*portValue);
    auto port = compilation.emplace<PortSymbol>("p", SourceLocation{}, true);
    port->internalSymbol = portValue;
    port->setType(compilation.getIntType());
    port->setParent(**portUnit, SymbolIndex(2));
    portValue->addPortBackref(*port);
    ObjectTable portObjects(1000, builtins->getCodes());
    REQUIRE(builtins->bind(portObjects));
    auto portId = portObjects.reference(static_cast<const Symbol*>(port));
    REQUIRE(portId);
    std::vector<OwnedRecord> portRecords;
    size_t ports = 0;
    for (uint64_t id = 1; id <= portObjects.size(); id++) {
        auto captured = captureSemanticObject(compilation, portObjects, ObjectId{id}, context);
        INFO((captured ? "captured port closure" : captured.error()));
        REQUIRE(captured);
        for (auto& record : *captured) {
            if (record.kind == RecordKind::Port) {
                ports++;
                auto payload = decodePortPayload(record.payload, builtins->getCodes());
                REQUIRE(payload);
                CHECK(payload->internalSymbol ==
                      *portObjects.reference(static_cast<const Symbol*>(portValue)));
                CHECK(payload->type.tag == ReferenceTag::Builtin);
                CHECK(payload->internalExpr.tag == ReferenceTag::Null);
            }
            if (record.kind == RecordKind::Variable) {
                auto payload = decodeVariablePayload(record.payload, builtins->getCodes());
                REQUIRE(payload);
                CHECK(payload->portBackrefs == std::vector<Reference>{*portId});
            }
            portRecords.push_back(std::move(record));
        }
    }
    CHECK(ports == 1);
    std::vector<RecordInput> portInputs;
    for (auto& record : portRecords)
        portInputs.push_back({record.kind, record.id, record.payload});
    auto portImage = writeRecordTables(portInputs, {});
    REQUIRE(portImage);
    auto portView = RecordTableView::read(*portImage);
    REQUIRE(portView);
    CHECK(indexSymbolScopes(*portView, builtins->getCodes()));
    CHECK(indexDeclaredTypeOwners(*portView, builtins->getCodes()));
    CHECK(validateDeclaredTypeLinks(*portView, builtins->getCodes()));
    CHECK(PortSnapshotAccess::capture(compilation, *port)->internalExpr == nullptr);
}
