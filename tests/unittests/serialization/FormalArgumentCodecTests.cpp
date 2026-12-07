// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeCodec.h"
#include "../../../source/serialization/FormalArgumentCodec.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/SyntaxTreeCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/symbols/SubroutineSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Formal argument wire fields preserve variable state and reject malformed input",
          "[slcu]") {
    FormalArgumentPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::FormalArgument);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.declaredType = ObjectId{UINT64_MAX};
    value.flags = 63;
    value.portBackrefs = {localReference(ObjectId{8}), localReference(ObjectId{8})};
    value.mergedVariable = localReference(ObjectId{3});
    value.defaultSyntax = SyntaxId{4};
    value.defaultValue = localReference(ObjectId{5});
    for (uint32_t direction = 1; direction <= 4; direction++) {
        for (uint32_t lifetime = 1; lifetime <= 2; lifetime++) {
            value.direction = direction;
            value.lifetime = lifetime;
            auto bytes = encodeFormalArgumentPayload(value);
            REQUIRE(bytes);
            auto decoded = decodeFormalArgumentPayload(*bytes, {}, 3);
            REQUIRE(decoded);
            CHECK(decoded->common == value.common);
            CHECK(decoded->declaredType == value.declaredType);
            CHECK(decoded->flags == value.flags);
            CHECK(decoded->direction == direction);
            CHECK(decoded->lifetime == lifetime);
            CHECK(decoded->portBackrefs == value.portBackrefs);
            CHECK(decoded->mergedVariable == value.mergedVariable);
            CHECK(decoded->defaultSyntax == value.defaultSyntax);
            CHECK(decoded->defaultValue == value.defaultValue);
            CHECK_FALSE(decodeFormalArgumentPayload(*bytes, {}, 2));
            CHECK_FALSE(validateVariablePayload(*bytes));
            CHECK_FALSE(encodeVariablePayload(value));
            for (size_t size = 0; size < bytes->size(); size++)
                CHECK_FALSE(validateFormalArgumentPayload(std::span(*bytes).first(size)));
            auto bad = *bytes;
            bad[bad.size() - 44] = byte{1};
            CHECK_FALSE(validateFormalArgumentPayload(bad));
            bad = *bytes;
            bad[bad.size() - 48] = byte{0};
            CHECK_FALSE(validateFormalArgumentPayload(bad));
            bytes->push_back(byte{0});
            CHECK_FALSE(validateFormalArgumentPayload(*bytes));
        }
    }
    auto valid = value;
    value.direction = 5;
    CHECK_FALSE(encodeFormalArgumentPayload(value));
    value = valid;
    value.flags = 64;
    CHECK_FALSE(encodeFormalArgumentPayload(value));
    value = valid;
    value.declaredType = {};
    CHECK_FALSE(encodeFormalArgumentPayload(value));
    value = valid;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    CHECK_FALSE(encodeFormalArgumentPayload(value));
    value = valid;
    const BuiltinReference builtin{RecordDomain::Object, 99};
    value.mergedVariable = {ReferenceTag::Builtin, RecordDomain::Object, 99};
    auto bytes = encodeFormalArgumentPayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateFormalArgumentPayload(*bytes));
    CHECK_FALSE(decodeFormalArgumentPayload(*bytes));
    CHECK(decodeFormalArgumentPayload(*bytes, std::span(&builtin, 1)));
    value.defaultValue = value.mergedVariable;
    CHECK_FALSE(encodeFormalArgumentPayload(value, std::span(&builtin, 1)));

    DeclaredTypePayload declared;
    declared.parent = localReference(ObjectId{1});
    std::vector<OwnedRecord> records = {
        {RecordKind::FormalArgument, 1, *encodeFormalArgumentPayload(valid)},
        {RecordKind::DeclaredType, UINT64_MAX, *encodeDeclaredTypePayload(declared)}};
    auto index = [&](uint64_t maxOwners, uint64_t maxEntries) {
        std::vector<RecordInput> inputs;
        for (auto& record : records)
            inputs.push_back({record.kind, record.id, record.payload});
        auto image = writeRecordTables(inputs, {});
        REQUIRE(image);
        auto view = RecordTableView::read(*image);
        REQUIRE(view);
        return indexDeclaredTypeOwners(*view, {}, maxOwners, maxEntries);
    };
    auto owners = index(1, 3);
    REQUIRE(owners);
    REQUIRE(owners->size() == 1);
    CHECK(owners->front().declaredType == valid.declaredType);
    CHECK_FALSE(index(0, 3));
    CHECK_FALSE(index(1, 2));
    declared.parent = localReference(ObjectId{2});
    records[1].payload = *encodeDeclaredTypePayload(declared);
    CHECK_FALSE(index(1, 3));
    records.pop_back();
    CHECK_FALSE(index(1, 3));
}

TEST_CASE("Formal argument byte restoration preserves deferred and cached defaults", "[slcu]") {
    auto tree = SyntaxTree::fromText("function int f(input int arg = 17); endfunction");
    REQUIRE(tree->diagnostics().empty());
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> syntaxNodes;
    std::vector<SourceLocation> locations;
    std::vector<std::vector<byte>> records;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto function = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(function);
        auto args = function->as<SubroutineSymbol>().getArguments();
        REQUIRE(args.size() == 1);
        auto initial = FormalArgumentSnapshotAccess::capture(producer, *args[0]);
        REQUIRE(initial);
        auto merged = producer.emplace<VariableSymbol>("merged", SourceLocation{},
                                                       VariableLifetime::Static);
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
            REQUIRE(&value == merged);
            return localReference(ObjectId{3});
        };
        auto declared = [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
            return localReference(ObjectId{2});
        };
        auto expression = [](const Expression& expr) -> nonstd::expected<Reference, std::string> {
            REQUIRE(&expr == &InvalidExpression::Instance);
            return localReference(ObjectId{4});
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        for (bool hasSyntax : {false, true}) {
            for (bool hasCache : {false, true}) {
                auto state = *initial;
                state.defaultSyntax = hasSyntax ? initial->defaultSyntax : nullptr;
                state.defaultValue = hasCache ? &InvalidExpression::Instance : nullptr;
                state.mergedVariable = merged;
                state.flags = VariableFlags::Const | VariableFlags::RefStatic;
                state.direction = ArgumentDirection::Ref;
                state.lifetime = VariableLifetime::Automatic;
                auto argument = FormalArgumentSnapshotAccess::restore(producer, state);
                REQUIRE(argument);
                auto payload = captureFormalArgument(producer, **argument, context, declared,
                                                     expression);
                REQUIRE(payload);
                records.push_back(*encodeFormalArgumentPayload(*payload));
                CHECK_FALSE(captureFormalArgument(producer, **argument, context, declared,
                                                  expression, {}, 100, 0));
                auto missing = [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
                    return Reference{};
                };
                CHECK_FALSE(
                    captureFormalArgument(producer, **argument, context, missing, expression));
                CHECK_FALSE(captureVariable(producer, **argument, context, declared));
            }
        }
    }
    Compilation destination;
    auto merged = destination.emplace<VariableSymbol>("merged", SourceLocation{},
                                                      VariableLifetime::Static);
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        return strings.at(size_t(id.value - 1));
    };
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        return locations.at(size_t(id.value - 1));
    };
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        return id.value <= syntaxNodes.size() ? syntaxNodes[size_t(id.value - 1)] : nullptr;
    };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{3}))
            return merged;
        return &destination.getIntType();
    };
    auto expression = [](const Reference& ref) -> const Expression* {
        return ref == localReference(ObjectId{4}) ? &InvalidExpression::Instance : nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    for (size_t i = 0; i < records.size(); i++) {
        auto payload = decodeFormalArgumentPayload(records[i]);
        REQUIRE(payload);
        auto state = decodeFormalArgumentSnapshot(*payload, context, expression);
        REQUIRE(state);
        auto argument = FormalArgumentSnapshotAccess::restore(destination, *state);
        REQUIRE(argument);
        CHECK((*argument)->getMergedVariable() == merged);
        CHECK((*argument)->flags.has(VariableFlags::Const | VariableFlags::RefStatic));
        CHECK((*argument)->direction == ArgumentDirection::Ref);
        CHECK((*argument)->lifetime == VariableLifetime::Automatic);
        auto captured = FormalArgumentSnapshotAccess::capture(destination, **argument);
        REQUIRE(captured);
        CHECK(bool(captured->defaultSyntax) == (i >= 2));
        CHECK(bool(captured->defaultValue) == (i % 2 != 0));
        CHECK(captured->defaultSyntax == state->defaultSyntax);
        CHECK(captured->defaultValue == state->defaultValue);
        CHECK_FALSE(restoreVariable(destination, *payload, context));
        auto bad = *payload;
        bad.mergedVariable = localReference(ObjectId{99});
        CHECK_FALSE(decodeFormalArgumentSnapshot(bad, context, expression));
        bad = *payload;
        bad.defaultSyntax = SyntaxId{UINT64_MAX};
        CHECK_FALSE(decodeFormalArgumentSnapshot(bad, context, expression));
        bad = *payload;
        bad.defaultValue = localReference(ObjectId{99});
        CHECK_FALSE(decodeFormalArgumentSnapshot(bad, context, expression));
    }
}

TEST_CASE("Formal argument wire restore binds saved default syntax only after publication",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("function int f(input int count = 7); endfunction");
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> syntaxNodes;
    std::vector<SourceLocation> locations;
    std::vector<byte> variableBytes, typeBytes;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto function = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(function);
        auto args = function->as<SubroutineSymbol>().getArguments();
        REQUIRE(args.size() == 1);
        auto source = args[0];
        REQUIRE(source);
        REQUIRE(source->kind == SymbolKind::FormalArgument);
        auto& variable = const_cast<FormalArgumentSymbol&>(source->as<FormalArgumentSymbol>());
        variable.flags |= VariableFlags::CompilerGenerated;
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
        auto payload = captureFormalArgument(producer, variable, {string, location, syntax, symbol},
                                             type, expression);
        REQUIRE(payload);
        auto bytes = encodeFormalArgumentPayload(*payload);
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
    FormalArgumentSymbol* variable = nullptr;
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref.value == 1 ? variable : nullptr;
    };
    auto payload = decodeFormalArgumentPayload(variableBytes);
    REQUIRE(payload);
    auto noExpression = [](const Reference&) -> const Expression* { return nullptr; };
    auto state = decodeFormalArgumentSnapshot(*payload, {string, location, syntax, symbol},
                                              noExpression);
    REQUIRE(state);
    auto restored = FormalArgumentSnapshotAccess::restore(destination, *state);
    REQUIRE(restored);
    variable = *restored;
    CHECK(variable->name == "count");
    CHECK(variable->flags.has(VariableFlags::CompilerGenerated));
    CHECK(variable->getParentScope() == nullptr);
    auto type = [&](const Reference& ref) -> const DeclaredType* {
        return ref.value == payload->declaredType.value ? variable->getDeclaredType().get()
                                                        : nullptr;
    };
    auto expression = [](const Reference&) -> const Expression* { return nullptr; };
    auto dimensions = [&](const Reference&) -> const VariableDimensions* { return nullptr; };
    auto declared = decodeDeclaredTypePayload(typeBytes);
    REQUIRE(declared);
    auto snapshot = decodeDeclaredTypeSnapshot(
        *declared, {symbol, type, expression, dimensions, syntax, location, {}});
    REQUIRE(snapshot);
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*variable->getDeclaredType(), *snapshot));
    CHECK(DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType())->type == nullptr);
    CHECK(FormalArgumentSnapshotAccess::capture(destination, *variable)->defaultValue == nullptr);
    CHECK(DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType())->initializer ==
          nullptr);
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members.push_back({variable, 1});
    scope.names.emplace_back("count", variable);
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    // Normal lazy binding is allowed only after the checkpoint has been restored.
    CHECK(variable->getType().getBitWidth() == 32);
    REQUIRE(variable->getDefaultValue());
    CHECK(variable->getDefaultValue()->kind == ExpressionKind::IntegerLiteral);
}
