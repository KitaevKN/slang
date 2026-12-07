// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/PortCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Port snapshots preserve deferred and cached state without binding", "[slcu]") {
    auto tree = SyntaxTree::fromText("int x = 17;");
    REQUIRE(tree->diagnostics().empty());
    auto initializer =
        tree->root().as<DataDeclarationSyntax>().declarators[0]->initializer->expr.get();
    Compilation destination;
    auto value = destination.emplace<VariableSymbol>("x", SourceLocation{},
                                                     VariableLifetime::Static);
    auto expr = destination.emplace<InvalidExpression>(nullptr, destination.getIntType());
    for (auto direction : {ArgumentDirection::In, ArgumentDirection::Out, ArgumentDirection::InOut,
                           ArgumentDirection::Ref}) {
        for (bool ansi : {false, true}) {
            for (bool cached : {false, true}) {
                PortSnapshot state;
                state.common.kind = SymbolKind::Port;
                state.common.name = "p";
                state.direction = direction;
                state.internalSymbol = value;
                state.isAnsiPort = ansi;
                state.initializerSyntax = initializer;
                state.externalLoc = initializer->getFirstToken().location();
                state.initializerLoc = state.externalLoc;
                if (cached) {
                    state.type = &destination.getIntType();
                    state.initializer = state.internalExpr = expr;
                }
                auto port = destination.emplace<PortSymbol>("", SourceLocation{}, false);
                REQUIRE(PortSnapshotAccess::restore(destination, *port, state));
                auto captured = PortSnapshotAccess::capture(destination, *port);
                REQUIRE(captured);
                CHECK(captured->internalSymbol == value);
                CHECK(captured->direction == direction);
                CHECK(captured->isAnsiPort == ansi);
                CHECK(captured->type == state.type);
                CHECK(captured->initializer == state.initializer);
                CHECK(captured->internalExpr == state.internalExpr);
                CHECK(captured->initializerSyntax == initializer);
                CHECK(captured->externalLoc == state.externalLoc);
                CHECK(captured->initializerLoc == state.initializerLoc);
                CHECK(port->getParentScope() == nullptr);
                CHECK(value->getFirstPortBackref() == nullptr);
                CHECK_FALSE(PortSnapshotAccess::restore(destination, *port, state));
            }
        }
    }
    PortSnapshot invalid;
    invalid.common.kind = SymbolKind::Port;
    invalid.internalExpr = expr;
    auto target = destination.emplace<PortSymbol>("", SourceLocation{}, false);
    CHECK_FALSE(PortSnapshotAccess::restore(destination, *target, invalid));
    invalid.internalExpr = nullptr;
    invalid.direction = ArgumentDirection(255);
    CHECK_FALSE(PortSnapshotAccess::restore(destination, *target, invalid));
    invalid.direction = ArgumentDirection::In;
    invalid.internalSymbol = &destination.getIntType();
    CHECK_FALSE(PortSnapshotAccess::restore(destination, *target, invalid));
    invalid.internalSymbol = nullptr;
    invalid.isNullPort = true;
    invalid.type = &destination.getVoidType();
    REQUIRE(PortSnapshotAccess::restore(destination, *target, invalid));
    CHECK(PortSnapshotAccess::capture(destination, *target)->isNullPort);
}

TEST_CASE("Port records validate references flags and exact framing", "[slcu]") {
    const BuiltinReference builtin{RecordDomain::Object, 103};
    const auto builtins = std::span(&builtin, 1);
    PortPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Port);
    value.common.name = StringId{1};
    value.internalSymbol = localReference(ObjectId{1});
    value.type = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    value.initializer = localReference(ObjectId{2});
    value.internalExpr = localReference(ObjectId{3});
    value.externalLoc = LocationId{UINT64_MAX};
    value.initializerSyntax = SyntaxId{4};
    value.initializerLoc = LocationId{5};
    for (uint32_t direction = 1; direction <= 4; direction++) {
        for (uint32_t flags = 0; flags < 4; flags++) {
            value.direction = direction;
            value.flags = flags;
            auto bytes = encodePortPayload(value, builtins);
            REQUIRE(bytes);
            auto decoded = decodePortPayload(*bytes, builtins);
            REQUIRE(decoded);
            CHECK(decoded->direction == direction);
            CHECK(decoded->flags == flags);
            CHECK(decoded->type == value.type);
            CHECK(decoded->internalSymbol == value.internalSymbol);
            CHECK(decoded->initializer == value.initializer);
            CHECK(decoded->internalExpr == value.internalExpr);
            CHECK(decoded->externalLoc == value.externalLoc);
            CHECK(decoded->initializerSyntax == value.initializerSyntax);
            CHECK(decoded->initializerLoc == value.initializerLoc);
            CHECK_FALSE(decodePortPayload(*bytes));
        }
    }
    auto bytes = *encodePortPayload(value, builtins);
    for (size_t size = 0; size < bytes.size(); size++)
        CHECK_FALSE(validatePortPayload(std::span(bytes).first(size)));
    bytes.push_back(byte{0});
    CHECK_FALSE(validatePortPayload(bytes));
    value.flags = 4;
    CHECK_FALSE(encodePortPayload(value, builtins));
    value.flags = 0;
    value.direction = 0;
    CHECK_FALSE(encodePortPayload(value, builtins));
    value.direction = 1;
    value.initializer = value.type;
    CHECK_FALSE(encodePortPayload(value, builtins));
    value.initializer = {};
    value.type = {};
    CHECK_FALSE(encodePortPayload(value, builtins));
    value.internalExpr = {};
    REQUIRE(encodePortPayload(value, builtins));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    CHECK_FALSE(encodePortPayload(value, builtins));
}

TEST_CASE("Port codec restores receiving pointers after producer destruction", "[slcu]") {
    const BuiltinReference builtin{RecordDomain::Object, 103};
    const auto builtins = std::span(&builtin, 1);
    auto tree = SyntaxTree::fromText("int x = 17;");
    auto initializer =
        tree->root().as<DataDeclarationSyntax>().declarators[0]->initializer->expr.get();
    auto location = initializer->getFirstToken().location();
    for (bool cached : {false, true}) {
        std::vector<byte> bytes;
        {
            Compilation producer;
            auto value = producer.emplace<VariableSymbol>("x", SourceLocation{},
                                                          VariableLifetime::Static);
            auto expr = producer.emplace<InvalidExpression>(nullptr, producer.getIntType());
            PortSnapshot state;
            state.common.kind = SymbolKind::Port;
            state.common.name = "p";
            state.internalSymbol = value;
            state.direction = ArgumentDirection::Out;
            state.isAnsiPort = true;
            state.initializerSyntax = initializer;
            state.externalLoc = state.initializerLoc = location;
            if (cached) {
                state.type = &producer.getIntType();
                state.initializer = state.internalExpr = expr;
            }
            auto port = producer.emplace<PortSymbol>("", SourceLocation{}, false);
            REQUIRE(PortSnapshotAccess::restore(producer, *port, state));
            auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
                return StringId{1};
            };
            auto loc = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
                return LocationId{value == location ? 1u : 0u};
            };
            auto syntax = [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
                REQUIRE(&node == initializer);
                return SyntaxId{1};
            };
            auto symbol = [&](const Symbol& symbol) -> nonstd::expected<Reference, std::string> {
                if (&symbol == value)
                    return localReference(ObjectId{1});
                REQUIRE(&symbol == &producer.getIntType());
                return Reference{ReferenceTag::Builtin, RecordDomain::Object, 103};
            };
            auto expression =
                [&](const Expression& expression) -> nonstd::expected<Reference, std::string> {
                REQUIRE(&expression == expr);
                return localReference(ObjectId{2});
            };
            auto payload = capturePort(producer, *port, {string, loc, syntax, symbol}, expression,
                                       builtins);
            REQUIRE(payload);
            auto encoded = encodePortPayload(*payload, builtins);
            REQUIRE(encoded);
            bytes = std::move(*encoded);
            CHECK_FALSE(capturePort(producer, *port, {string, loc, syntax, symbol}, expression,
                                    builtins, 10, 0));
        }
        Compilation destination;
        auto value = destination.emplace<VariableSymbol>("x", SourceLocation{},
                                                         VariableLifetime::Static);
        auto expr = destination.emplace<InvalidExpression>(nullptr, destination.getIntType());
        auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
            return "p"sv;
        };
        auto loc = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
            return id.value ? location : SourceLocation{};
        };
        auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
            return id.value == 1 ? initializer : nullptr;
        };
        auto symbol = [&](const Reference& ref) -> const Symbol* {
            if (ref.tag == ReferenceTag::Builtin)
                return &destination.getIntType();
            return ref.value == 1 ? value : nullptr;
        };
        auto expression = [&](const Reference& ref) -> const Expression* {
            return ref.value == 2 ? expr : nullptr;
        };
        auto payload = decodePortPayload(bytes, builtins);
        REQUIRE(payload);
        auto state = decodePortSnapshot(*payload, {string, loc, syntax, symbol}, expression,
                                        builtins);
        REQUIRE(state);
        auto target = destination.emplace<PortSymbol>("", SourceLocation{}, false);
        REQUIRE(PortSnapshotAccess::restore(destination, *target, *state));
        auto restored = PortSnapshotAccess::capture(destination, *target);
        REQUIRE(restored);
        CHECK(restored->internalSymbol == value);
        CHECK(restored->type == (cached ? &destination.getIntType() : nullptr));
        CHECK(restored->initializer == (cached ? expr : nullptr));
        CHECK(restored->internalExpr == (cached ? expr : nullptr));
        CHECK(restored->initializerSyntax == initializer);
        CHECK(restored->externalLoc == location);
        CHECK(value->getFirstPortBackref() == nullptr);
        payload->internalSymbol = {ReferenceTag::Builtin, RecordDomain::Object, 103};
        CHECK_FALSE(
            decodePortSnapshot(*payload, {string, loc, syntax, symbol}, expression, builtins));
    }
}
