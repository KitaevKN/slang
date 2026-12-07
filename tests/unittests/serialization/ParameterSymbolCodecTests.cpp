// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeCodec.h"
#include "../../../source/serialization/ParameterSymbolCodec.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/PortSymbols.h"
#include "slang/ast/types/Type.h"
#include "slang/serialization/CompiledUnitFormat.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Parameter codec restores deferred evaluation in its embedded declared type", "[slcu]") {
    auto tree = SyntaxTree::fromText("parameter int count = 7;");
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> syntaxNodes;
    std::vector<SourceLocation> locations;
    std::vector<byte> variableBytes, typeBytes;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        REQUIRE(source->kind == SymbolKind::Parameter);
        auto& variable = const_cast<ParameterSymbol&>(source->as<ParameterSymbol>());
        variable.setIsFromConfig(true);
        variable.defaultValSyntax = variable.getSyntax();
        auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(text);
            return StringId{strings.size()};
        };
        auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
            locations.push_back(value);
            return LocationId{locations.size()};
        };
        auto syntax = [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
            syntaxNodes.push_back(&node);
            return SyntaxId{syntaxNodes.size()};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            REQUIRE(&value == source);
            return localReference(ObjectId{1});
        };
        auto type = [&](const DeclaredType& value) -> nonstd::expected<Reference, std::string> {
            REQUIRE(&value == variable.getDeclaredType().get());
            return localReference(ObjectId{2});
        };
        auto expression = [](const Expression&) -> nonstd::expected<Reference, std::string> {
            FAIL("initializer must stay unresolved");
            return Reference{};
        };
        auto dimensions =
            [](const VariableDimensions&) -> nonstd::expected<Reference, std::string> {
            return localReference(ObjectId{3});
        };
        auto payload = captureParameterSymbol(
            producer, variable, {string, location, syntax, symbol}, type,
            [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
                FAIL("deferred parameter must not have a cached value");
                return ValueId{};
            });
        REQUIRE(payload);
        auto bytes = encodeParameterSymbolPayload(*payload);
        REQUIRE(bytes);
        variableBytes = std::move(*bytes);
        auto declared =
            captureDeclaredType(*variable.getDeclaredType(),
                                {symbol, type, expression, dimensions, syntax, location, {}});
        REQUIRE(declared);
        CHECK(declared->type.tag == ReferenceTag::Null);
        CHECK(declared->initializer.tag == ReferenceTag::Null);
        bytes = encodeDeclaredTypePayload(*declared);
        REQUIRE(bytes);
        typeBytes = std::move(*bytes);
    }
    Compilation destination;
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (!id.value || id.value > strings.size())
            return nonstd::make_unexpected("missing string"s);
        return strings[size_t(id.value - 1)];
    };
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        if (!id.value || id.value > locations.size())
            return nonstd::make_unexpected("missing location"s);
        return locations[size_t(id.value - 1)];
    };
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        return id.value && id.value <= syntaxNodes.size() ? syntaxNodes[size_t(id.value - 1)]
                                                          : nullptr;
    };
    ParameterSymbol* variable = nullptr;
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref.value == 1 ? variable : nullptr;
    };
    auto payload = decodeParameterSymbolPayload(variableBytes);
    REQUIRE(payload);
    auto restored = restoreParameterSymbol(destination, *payload,
                                           {string, location, syntax, symbol},
                                           [](ValueId) -> const ConstantValue* {
                                               FAIL("absent cache must not be resolved");
                                               return nullptr;
                                           });
    REQUIRE(restored);
    variable = *restored;
    CHECK(variable->name == "count");
    CHECK(variable->isFromConfig());
    CHECK(variable->defaultValSyntax == variable->getSyntax());
    CHECK(variable->getParentScope() == nullptr);
    auto type = [&](const Reference& ref) -> const DeclaredType* {
        return ref.value == payload->declaredType.value ? variable->getDeclaredType().get()
                                                        : nullptr;
    };
    auto expression = [](const Reference&) -> const Expression* { return nullptr; };
    auto dimensions = [&](const Reference&) -> const VariableDimensions* {
        return &tree->root()
                    .as<ParameterDeclarationStatementSyntax>()
                    .parameter->as<ParameterDeclarationSyntax>()
                    .declarators[0]
                    ->dimensions;
    };
    auto declared = decodeDeclaredTypePayload(typeBytes);
    REQUIRE(declared);
    auto snapshot = decodeDeclaredTypeSnapshot(
        *declared, {symbol, type, expression, dimensions, syntax, location, {}});
    REQUIRE(snapshot);
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*variable->getDeclaredType(), *snapshot));
    CHECK(DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType())->type == nullptr);
    CHECK(DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType())->initializer ==
          nullptr);
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members.push_back({variable, 1});
    scope.names.emplace_back("count", variable);
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    CHECK(ParameterSymbolSnapshotAccess::capture(destination, *variable)->value == nullptr);
    // Normal lazy binding is allowed only after the checkpoint has been restored.
    CHECK(variable->getValue().integer() == SVInt(32, 7, true));
    CHECK(variable->getType().getBitWidth() == 32);
    REQUIRE(variable->getInitializer());
    CHECK(variable->getInitializer()->kind == ExpressionKind::IntegerLiteral);
}

TEST_CASE("Parameter codec preserves a cached value without performing pending coercion",
          "[slcu]") {
    std::vector<byte> bytes, constantBytes;
    std::string name;
    {
        Compilation producer;
        auto parameter = producer.emplace<ParameterSymbol>("cached", SourceLocation{}, true, true);
        parameter->setType(producer.getByteType());
        parameter->setValue(producer, ConstantValue(SVInt(32, 511, false)), true);
        auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
            name = text;
            return StringId{1};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            return SyntaxId{};
        };
        auto symbol = [](const Symbol&) -> nonstd::expected<Reference, std::string> {
            return Reference{};
        };
        auto type = [&](const DeclaredType& input) -> nonstd::expected<Reference, std::string> {
            CHECK(&input == parameter->getDeclaredType().get());
            return localReference(ObjectId{2});
        };
        auto constant = [&](const ConstantValue& input) -> nonstd::expected<ValueId, std::string> {
            CHECK(input.integer().getBitWidth() == 32);
            constantBytes = slang::serialization::encodeInteger(input.integer());
            return ValueId{3};
        };
        auto payload = captureParameterSymbol(producer, *parameter,
                                              {string, location, syntax, symbol}, type, constant);
        REQUIRE(payload);
        CHECK(payload->flags == 11);
        auto encoded = encodeParameterSymbolPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
        auto badType = [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
            return Reference{ReferenceTag::External, RecordDomain::Object, 2};
        };
        CHECK_FALSE(captureParameterSymbol(producer, *parameter, {string, location, syntax, symbol},
                                           badType, constant));
        auto badValue = [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
            return ValueId{};
        };
        CHECK_FALSE(captureParameterSymbol(producer, *parameter, {string, location, syntax, symbol},
                                           type, badValue));
        CHECK_FALSE(captureParameterSymbol(producer, *parameter, {string, location, syntax, symbol},
                                           type, constant, {}, 100, 1));
    }
    Compilation destination;
    SVInt integer;
    REQUIRE(slang::serialization::decodeInteger(constantBytes, integer) ==
            slang::serialization::IntegerDecodeError::None);
    const auto constant = destination.allocConstant(ConstantValue(std::move(integer)));
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        REQUIRE(id == StringId{1});
        return name;
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [](const Reference&) -> const Symbol* { return nullptr; };
    auto value = [&](ValueId id) -> const ConstantValue* {
        return id == ValueId{3} ? constant : nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto payload = decodeParameterSymbolPayload(bytes);
    REQUIRE(payload);
    auto restored = restoreParameterSymbol(destination, *payload, context, value);
    REQUIRE(restored);
    auto snapshot = ParameterSymbolSnapshotAccess::capture(destination, **restored);
    REQUIRE(snapshot);
    CHECK(snapshot->value == constant);
    CHECK(snapshot->needsCoercion);
    CHECK(snapshot->isLocal);
    CHECK(snapshot->isPort);
    CHECK(snapshot->value->integer().getBitWidth() == 32);
    CHECK(DeclaredTypeSnapshotAccess::capture(*(*restored)->getDeclaredType())->type == nullptr);
    name.assign(name.size(), 'x');
    CHECK((*restored)->name == "cached");
    payload->value = ValueId{99};
    CHECK_FALSE(restoreParameterSymbol(destination, *payload, context, value));
    payload->value = ValueId{3};
    payload->defaultValSyntax = SyntaxId{99};
    CHECK_FALSE(restoreParameterSymbol(destination, *payload, context, value));
}

TEST_CASE("Parameter port fixups validate all targets before preserving list order", "[slcu]") {
    Compilation compilation;
    auto unit = CompilationUnitSnapshotAccess::restore(compilation, compilation.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    auto variable = compilation.emplace<ParameterSymbol>("v", SourceLocation{}, true, false);
    auto first = compilation.emplace<PortSymbol>("a", SourceLocation{}, true);
    auto second = compilation.emplace<PortSymbol>("b", SourceLocation{}, true);
    ScopeSnapshot scope;
    scope.members = {{variable, 1}, {first, 2}, {second, 3}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    Reference refs[] = {localReference(ObjectId{3}), localReference(ObjectId{2}),
                        localReference(ObjectId{3})};
    auto resolve = [&](const Reference& ref) -> const Symbol* {
        if (ref.value == 2)
            return first;
        if (ref.value == 3)
            return second;
        return variable;
    };
    auto wrong = refs[1];
    refs[1] = localReference(ObjectId{1});
    CHECK_FALSE(restoreValuePortBackrefs(compilation, *variable, refs, resolve));
    CHECK(variable->getFirstPortBackref() == nullptr);
    refs[1] = wrong;
    CHECK_FALSE(restoreValuePortBackrefs(compilation, *variable, refs, resolve, {}, 2));
    REQUIRE(restoreValuePortBackrefs(compilation, *variable, refs, resolve));
    auto port = variable->getFirstPortBackref();
    REQUIRE(port);
    CHECK(port->port.get() == second);
    port = port->getNextBackreference();
    REQUIRE(port);
    CHECK(port->port.get() == first);
    port = port->getNextBackreference();
    REQUIRE(port);
    CHECK(port->port.get() == second);
    CHECK(port->getNextBackreference() == nullptr);
    CHECK_FALSE(restoreValuePortBackrefs(compilation, *variable, refs, resolve));
    auto intern = [&](const Symbol& input) -> nonstd::expected<Reference, std::string> {
        return localReference(ObjectId{&input == first ? 2u : 3u});
    };
    auto captured = captureValuePortBackrefs(*variable, intern);
    REQUIRE(captured);
    CHECK(std::ranges::equal(*captured, refs));
    CHECK_FALSE(captureValuePortBackrefs(*variable, intern, {}, 2));
}
