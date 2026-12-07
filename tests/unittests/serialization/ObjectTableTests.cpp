// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DefinitionCodec.h"
#include "../../../source/serialization/ObjectTable.h"
#include "Test.h"

#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/NetType.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Semantic object identities unify types with symbols and preserve encounter order",
          "[slcu]") {
    Compilation compilation;
    auto variable = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                        VariableLifetime::Static);
    ObjectTable table;
    auto first = table.reference(variable);
    REQUIRE(first);
    CHECK(first->tag == ReferenceTag::Local);
    CHECK(first->value == 1);
    auto type = table.reference(&compilation.getIntType());
    REQUIRE(type);
    CHECK(type->value == 2);
    const Symbol* symbol = &compilation.getIntType();
    auto same = table.reference(symbol);
    REQUIRE(same);
    CHECK(*same == *type);
    auto declaredType = table.reference(variable->getDeclaredType().get());
    REQUIRE(declaredType);
    CHECK(declaredType->value == 3);
    CHECK(table.size() == 3);
    auto object = table.getObject(ObjectId{1});
    REQUIRE(object);
    CHECK(std::get<const Symbol*>(*object) == variable);
    CHECK_FALSE(table.getObject(ObjectId{}));
    CHECK_FALSE(table.getObject(ObjectId{UINT64_MAX}));
    auto null = table.reference(static_cast<const Expression*>(nullptr));
    REQUIRE(null);
    CHECK(null->tag == ReferenceTag::Null);
    CHECK(table.size() == 3);
    ObjectTable other;
    REQUIRE(other.reference(symbol));
    auto otherVariable = other.reference(variable);
    REQUIRE(otherVariable);
    CHECK(otherVariable->value == 2);
}

TEST_CASE("Nonlocal semantic identities are canonical and cannot replace emitted local IDs",
          "[slcu]") {
    Compilation compilation;
    const Symbol* a = &compilation.getIntType();
    const Symbol* b = &compilation.getWireNetType();
    BuiltinReference builtins[] = {{RecordDomain::Object, 7}};
    ObjectTable table(2, builtins);
    Reference builtin{ReferenceTag::Builtin, RecordDomain::Object, 7};
    Reference external{ReferenceTag::External, RecordDomain::Object, 9};
    REQUIRE(table.bind(a, builtin));
    REQUIRE(table.bind(a, builtin));
    CHECK_FALSE(table.bind(b, builtin));
    CHECK_FALSE(table.bind(a, external));
    REQUIRE(table.bind(b, external));
    CHECK(table.size() == 0);
    CHECK(table.getIdentityCount() == 2);
    auto ref = table.reference(a);
    REQUIRE(ref);
    CHECK(*ref == builtin);
    ref = table.reference(b);
    REQUIRE(ref);
    CHECK(*ref == external);
    auto variable = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                        VariableLifetime::Static);
    CHECK_FALSE(table.reference(variable));
    CHECK_FALSE(table.bind(variable, {ReferenceTag::External, RecordDomain::Object, 10}));
    CHECK_FALSE(table.bind(static_cast<const Symbol*>(nullptr), external));
    CHECK_FALSE(table.bind(variable, {ReferenceTag::Local, RecordDomain::Object, 1}));
    CHECK_FALSE(table.bind(variable, {ReferenceTag::External, RecordDomain::Library, 1}));
    ObjectTable local;
    REQUIRE(local.reference(a));
    CHECK_FALSE(local.bind(a, external));
    CHECK_FALSE(local.bind(b, builtin));
    ObjectTable empty(0);
    REQUIRE(empty.reference(static_cast<const Symbol*>(nullptr)));
    CHECK_FALSE(empty.reference(a));
}

TEST_CASE("Definition capture discovers semantic edges in one shared object queue", "[slcu]") {
    auto tree = SyntaxTree::fromText("module m #(parameter int N = 2); endmodule");
    Compilation compilation;
    compilation.addSyntaxTree(tree);
    auto& definition = compilation.getDefinitions()[0]->as<DefinitionSymbol>();
    BuiltinReference builtins[] = {{RecordDomain::Object, 42}};
    ObjectTable table(4, builtins);
    REQUIRE(table.bind(&compilation.getWireNetType(),
                       {ReferenceTag::Builtin, RecordDomain::Object, 42}));
    auto root = table.reference(&definition);
    REQUIRE(root);
    std::vector<std::string> strings;
    auto string = [&](std::string_view value) -> nonstd::expected<StringId, std::string> {
        auto it = std::ranges::find(strings, value);
        if (it == strings.end()) {
            strings.emplace_back(value);
            return StringId{strings.size()};
        }
        return StringId{uint64_t(it - strings.begin()) + 1};
    };
    auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
        return LocationId{};
    };
    std::vector<const SyntaxNode*> syntaxNodes;
    auto syntax = [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        syntaxNodes.push_back(&node);
        return SyntaxId{syntaxNodes.size()};
    };
    auto symbol = [&](const Symbol& node) { return table.reference(&node); };
    auto expression = [&](const Expression& node) { return table.reference(&node); };
    auto syntaxTree = [&](const SyntaxTree& node) { return table.reference(&node); };
    auto library = [](const SourceLibrary&) -> nonstd::expected<Reference, std::string> {
        return Reference{ReferenceTag::Local, RecordDomain::Library, 1};
    };
    DefinitionCaptureContext context{
        {string, location, syntax, symbol}, library, expression, syntaxTree, builtins};
    auto object = table.getObject(ObjectId{root->value});
    REQUIRE(object);
    // Capture grows the queue; the copied item remains valid throughout discovery.
    auto payload = captureDefinition(compilation,
                                     std::get<const Symbol*>(*object)->as<DefinitionSymbol>(),
                                     context);
    REQUIRE(payload);
    CHECK(payload->parent.value == 2);
    CHECK(payload->defaultNetType.tag == ReferenceTag::Builtin);
    CHECK(payload->syntaxTree.value == 3);
    CHECK(table.size() == 3);
    CHECK(table.getIdentityCount() == 4);
    auto parent = table.getObject(ObjectId{2});
    auto savedTree = table.getObject(ObjectId{3});
    REQUIRE(parent);
    REQUIRE(savedTree);
    CHECK(std::get<const Symbol*>(*parent) == &definition.getParentScope()->asSymbol());
    CHECK(std::get<const SyntaxTree*>(*savedTree) == tree.get());
    auto repeated = captureDefinition(compilation, definition, context);
    REQUIRE(repeated);
    CHECK(repeated->parent == payload->parent);
    CHECK(repeated->syntaxTree == payload->syntaxTree);
    CHECK(table.size() == 3);
    REQUIRE(encodeDefinitionPayload(*payload, builtins));
}
