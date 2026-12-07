// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DefinitionCodec.h"
#include "../../../source/serialization/DefinitionRegistrySnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/AttributeSymbol.h"
#include "slang/ast/types/NetType.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Definition codec restores parameters binds and registry ownership", "[slcu]") {
    auto tree = SyntaxTree::fromText(R"(
interface sample #(parameter int N = 2, parameter type T = int)(input logic clk);
    timeunit 10ns;
    timeprecision 1ps;
    logic value;
    modport mp(input value);
endinterface
bind sample helper inst();
)");
    REQUIRE(tree->diagnostics().empty());
    auto configTree = SyntaxTree::fromText(
        "config cfg; design sample; default liblist work; endconfig");
    REQUIRE(configTree->diagnostics().empty());
    auto& config = configTree->root().as<ConfigDeclarationSyntax>();
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> nodes;
    std::vector<byte> bytes;
    DefinitionRegistrySnapshot registry;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto definitions = producer.getDefinitions();
        REQUIRE(definitions.size() == 1);
        auto& definition = const_cast<DefinitionSymbol&>(definitions[0]->as<DefinitionSymbol>());
        definition.modports.emplace("zz");
        BindDirectiveInfo bind;
        bind.bindSyntax =
            &tree->root().as<CompilationUnitSyntax>().members[1]->as<BindDirectiveSyntax>();
        bind.configRuleSyntax = config.rules[0];
        bind.configBlockSyntax = &config;
        bind.instantiationDefSyntax = definition.getSyntax();
        bind.isNewConfigRoot = true;
        const SourceLibrary* libraries[] = {&producer.getDefaultLibrary()};
        bind.liblist = libraries;
        definition.bindDirectives.push_back(bind);
        auto constant = producer.allocConstant(ConstantValue(SVInt(32, 7, true)));
        auto attribute = producer.emplace<AttributeSymbol>("keep", SourceLocation{}, *constant);
        const AttributeSymbol* attributes[] = {attribute};
        producer.setAttributes(definition, attributes);
        auto string = [&](std::string_view value) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(value);
            return StringId{strings.size()};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [&](const SyntaxNode& value) -> nonstd::expected<SyntaxId, std::string> {
            nodes.push_back(&value);
            return SyntaxId{nodes.size()};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            uint64_t id = 0;
            if (&value == &definition.getParentScope()->asSymbol())
                id = 1;
            else if (&value == &producer.getWireNetType())
                id = 2;
            else if (&value == attribute)
                id = 3;
            REQUIRE(id);
            return Reference{ReferenceTag::Local, RecordDomain::Object, id};
        };
        auto library = [&](const SourceLibrary& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == &producer.getDefaultLibrary());
            return Reference{ReferenceTag::Local, RecordDomain::Library, 1};
        };
        auto expression = [](const Expression&) -> nonstd::expected<Reference, std::string> {
            FAIL("unexpected expression edge");
            return Reference{};
        };
        auto syntaxTree = [&](const SyntaxTree& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == tree.get());
            return Reference{ReferenceTag::Local, RecordDomain::Object, 4};
        };
        DefinitionCaptureContext context{
            {string, location, syntax, symbol}, library, expression, syntaxTree, {}};
        CHECK_FALSE(captureDefinition(producer, definition, context, 0));
        CHECK_FALSE(captureDefinition(producer, definition, context, 100, 0));
        CHECK(strings.empty());
        auto payload = captureDefinition(producer, definition, context);
        REQUIRE(payload);
        auto encoded = encodeDefinitionPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
        auto capturedRegistry = DefinitionRegistrySnapshotAccess::capture(producer);
        REQUIRE(capturedRegistry);
        registry = std::move(*capturedRegistry);
    }
    Compilation destination;
    auto parent = CompilationUnitSnapshotAccess::restore(destination,
                                                         destination.getDefaultLibrary(), {});
    REQUIRE(parent);
    auto constant = destination.allocConstant(ConstantValue(SVInt(32, 7, true)));
    auto attribute = destination.emplace<AttributeSymbol>("keep", SourceLocation{}, *constant);
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        return strings.at(size_t(id.value - 1));
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* { return nodes.at(size_t(id.value - 1)); };
    bool wrongScope = false, wrongNet = false, missingTree = false, missingLibrary = false;
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref.value == 1)
            return wrongScope ? static_cast<const Symbol*>(&destination.getWireNetType()) : *parent;
        if (ref.value == 2)
            return wrongNet ? static_cast<const Symbol*>(*parent) : &destination.getWireNetType();
        return ref.value == 3 ? attribute : nullptr;
    };
    auto library = [&](const Reference&) -> const SourceLibrary* {
        return missingLibrary ? nullptr : &destination.getDefaultLibrary();
    };
    auto expression = [](const Reference&) -> const Expression* { return nullptr; };
    auto syntaxTree = [&](const Reference&) -> const SyntaxTree* {
        return missingTree ? nullptr : tree.get();
    };
    DefinitionRestoreContext context{
        {string, location, syntax, symbol}, library, expression, syntaxTree, {}};
    auto payload = decodeDefinitionPayload(bytes);
    REQUIRE(payload);
    CHECK_FALSE(restoreDefinition(destination, *payload, context, 0));
    CHECK_FALSE(restoreDefinition(destination, *payload, context, 100, 0));
    for (auto flag : {&wrongScope, &wrongNet, &missingTree, &missingLibrary}) {
        *flag = true;
        CHECK_FALSE(restoreDefinition(destination, *payload, context));
        *flag = false;
    }
    auto invalid = *payload;
    std::swap(invalid.modports[0], invalid.modports[1]);
    CHECK_FALSE(restoreDefinition(destination, invalid, context));
    invalid = *payload;
    invalid.binds[0].syntax = payload->common.syntax;
    CHECK_FALSE(restoreDefinition(destination, invalid, context));
    invalid = *payload;
    invalid.portList = payload->common.syntax;
    CHECK_FALSE(restoreDefinition(destination, invalid, context));
    invalid = *payload;
    invalid.common.syntax = payload->binds[0].syntax;
    CHECK_FALSE(restoreDefinition(destination, invalid, context));
    for (auto field : {&BindPayload::configRule, &BindPayload::configBlock,
                       &BindPayload::instantiationDefinition}) {
        invalid = *payload;
        invalid.binds[0].*field = payload->portList;
        CHECK_FALSE(restoreDefinition(destination, invalid, context));
    }
    CHECK(destination.getDefinitions().empty());
    auto restored = restoreDefinition(destination, *payload, context);
    REQUIRE(restored);
    auto saved = restored->get();
    CHECK(saved->name == "sample");
    CHECK(saved->definitionKind == DefinitionKind::Interface);
    CHECK(saved->getParentScope() == *parent);
    CHECK(&saved->sourceLibrary == &destination.getDefaultLibrary());
    CHECK(&saved->defaultNetType == &destination.getWireNetType());
    CHECK(saved->syntaxTree == tree.get());
    REQUIRE(saved->parameters.size() == 2);
    CHECK(saved->parameters[0].name == "N");
    CHECK(saved->parameters[1].isTypeParam);
    CHECK(saved->modports.contains("mp"));
    CHECK(saved->modports.contains("zz"));
    REQUIRE(saved->bindDirectives.size() == 1);
    CHECK(saved->bindDirectives[0].isNewConfigRoot);
    REQUIRE(saved->bindDirectives[0].liblist.size() == 1);
    CHECK(saved->bindDirectives[0].liblist[0] == &destination.getDefaultLibrary());
    REQUIRE(destination.getAttributes(*saved).size() == 1);
    CHECK(destination.getAttributes(*saved)[0] == attribute);
    registry.ownedDefinitions = {saved};
    for (auto& entry : registry.names) {
        REQUIRE(entry.scope == nullptr);
        entry.definitions = {saved};
    }
    for (auto& entry : registry.syntax) {
        REQUIRE(entry.scope == nullptr);
        entry.definition = saved;
    }
    std::vector<std::unique_ptr<DefinitionSymbol>> storage;
    storage.push_back(std::move(*restored));
    REQUIRE(DefinitionRegistrySnapshotAccess::restore(destination, registry, storage));
    CHECK(storage.empty());
    strings.clear();
    nodes.clear();
    REQUIRE(destination.getDefinitions().size() == 1);
    CHECK(destination.getDefinitions()[0] == saved);
    CHECK(saved->parameters[0].name == "N");
    CHECK(saved->modports.contains("zz"));
}
