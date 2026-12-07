// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/StatementBlockCodec.h"
#include "../../../source/serialization/SubroutineSnapshot.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Statement block wire fields validate kind, framing and aggregate limits", "[slcu]") {
    StatementBlockPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::StatementBlock);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.blocks = {localReference(ObjectId{2}), localReference(ObjectId{2})};
    value.statement = localReference(ObjectId{3});
    for (uint32_t kind = 1; kind <= 4; kind++) {
        for (uint32_t lifetime = 1; lifetime <= 2; lifetime++) {
            value.blockKind = kind;
            value.lifetime = lifetime;
            auto bytes = encodeStatementBlockPayload(value);
            REQUIRE(bytes);
            auto decoded = decodeStatementBlockPayload(*bytes, {}, 3);
            REQUIRE(decoded);
            CHECK(decoded->common == value.common);
            CHECK(decoded->blockKind == kind);
            CHECK(decoded->lifetime == lifetime);
            CHECK(decoded->statement == value.statement);
            CHECK(decoded->blocks == value.blocks);
            CHECK_FALSE(decodeStatementBlockPayload(*bytes, {}, 2));
            for (size_t size = 0; size < bytes->size(); size++)
                CHECK_FALSE(validateStatementBlockPayload(std::span(*bytes).first(size)));
            auto bad = *bytes;
            auto offset = 8 + encodeSymbolPayload(value.common)->size();
            bad[offset] = byte{0};
            CHECK_FALSE(validateStatementBlockPayload(bad));
            bad = *bytes;
            bad[offset + 8 + 2] = byte{1};
            CHECK_FALSE(validateStatementBlockPayload(bad));
            bytes->push_back(byte{0});
            CHECK_FALSE(validateStatementBlockPayload(*bytes));
        }
    }
    auto valid = value;
    value.blockKind = 5;
    CHECK_FALSE(encodeStatementBlockPayload(value));
    value = valid;
    value.lifetime = 0;
    CHECK_FALSE(encodeStatementBlockPayload(value));
    value = valid;
    value.blocks[0] = {};
    CHECK_FALSE(encodeStatementBlockPayload(value));
    value = valid;
    const BuiltinReference builtin{RecordDomain::Object, 99};
    value.blocks[0] = {ReferenceTag::Builtin, RecordDomain::Object, 99};
    auto bytes = encodeStatementBlockPayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateStatementBlockPayload(*bytes));
    CHECK_FALSE(decodeStatementBlockPayload(*bytes));
    CHECK(decodeStatementBlockPayload(*bytes, std::span(&builtin, 1)));
    value.statement = value.blocks[0];
    CHECK_FALSE(encodeStatementBlockPayload(value, std::span(&builtin, 1)));
    value = valid;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Subroutine);
    CHECK_FALSE(encodeStatementBlockPayload(value));
}

TEST_CASE("Statement block bytes retain receiving nested identities and cached statements",
          "[slcu]") {
    std::vector<std::vector<byte>> records;
    {
        Compilation producer;
        auto child = producer.emplace<StatementBlockSymbol>(producer, "child", SourceLocation{},
                                                            StatementBlockKind::Sequential,
                                                            VariableLifetime::Automatic);
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            return StringId{1};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("no syntax in cached fixture");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == child);
            return localReference(ObjectId{2});
        };
        auto statement = [](const Statement& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == &InvalidStatement::Instance);
            return localReference(ObjectId{3});
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        for (auto kind : {StatementBlockKind::Sequential, StatementBlockKind::JoinAll,
                          StatementBlockKind::JoinAny, StatementBlockKind::JoinNone}) {
            for (auto lifetime : {VariableLifetime::Automatic, VariableLifetime::Static}) {
                for (bool cached : {false, true}) {
                    StatementBlockSnapshot state;
                    state.common.kind = SymbolKind::StatementBlock;
                    state.common.name = "block";
                    state.blockKind = kind;
                    state.defaultLifetime = lifetime;
                    state.blocks = {child, child};
                    if (cached)
                        state.statement = &InvalidStatement::Instance;
                    auto native = StatementBlockSnapshotAccess::restore(producer, state);
                    REQUIRE(native);
                    state.blocks.assign(2, nullptr);
                    auto raw = StatementBlockSnapshotAccess::capture(producer, **native);
                    REQUIRE(raw);
                    CHECK(raw->blocks == std::vector<const StatementBlockSymbol*>{child, child});
                    auto payload = captureStatementBlock(producer, **native, context, statement);
                    REQUIRE(payload);
                    records.push_back(*encodeStatementBlockPayload(*payload));
                    CHECK_FALSE(
                        captureStatementBlock(producer, **native, context, statement, {}, 1));
                    CHECK_FALSE(
                        captureStatementBlock(producer, **native, context, statement, {}, 2, 0));
                }
            }
        }
    }
    Compilation destination;
    auto child = destination.emplace<StatementBlockSymbol>(destination, "child", SourceLocation{},
                                                           StatementBlockKind::Sequential,
                                                           VariableLifetime::Automatic);
    auto wrong = destination.emplace<VariableSymbol>("wrong", SourceLocation{},
                                                     VariableLifetime::Static);
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        return "block"sv;
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{2}))
            return child;
        return wrong;
    };
    auto statement = [](const Reference& ref) -> const Statement* {
        return ref == localReference(ObjectId{3}) ? &InvalidStatement::Instance : nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    for (size_t i = 0; i < records.size(); i++) {
        auto payload = decodeStatementBlockPayload(records[i]);
        REQUIRE(payload);
        auto state = decodeStatementBlockSnapshot(*payload, context, statement, {}, 2);
        REQUIRE(state);
        auto native = StatementBlockSnapshotAccess::restore(destination, *state);
        REQUIRE(native);
        CHECK((*native)->blockKind == *WireEnum<StatementBlockKind>::decode(uint32_t(i / 4 + 1)));
        CHECK((*native)->defaultLifetime ==
              (i % 4 < 2 ? VariableLifetime::Automatic : VariableLifetime::Static));
        CHECK((*native)->tryGetStatement() == (i % 2 ? &InvalidStatement::Instance : nullptr));
        CHECK(state->blocks == std::vector<const StatementBlockSymbol*>{child, child});
        CHECK_FALSE(decodeStatementBlockSnapshot(*payload, context, statement, {}, 1));
        payload->blocks[0] = localReference(ObjectId{99});
        CHECK_FALSE(decodeStatementBlockSnapshot(*payload, context, statement));
        payload->blocks[0] = localReference(ObjectId{2});
        payload->statement = localReference(ObjectId{99});
        CHECK_FALSE(decodeStatementBlockSnapshot(*payload, context, statement));
    }
    StatementBlockSnapshot state;
    state.common.kind = SymbolKind::StatementBlock;
    state.blocks = {child};
    CHECK_FALSE(StatementBlockSnapshotAccess::restore(destination, *child, state));
    state.blocks = {nullptr};
    CHECK_FALSE(StatementBlockSnapshotAccess::restore(destination, state));
    Compilation foreign;
    auto foreignBlock = foreign.emplace<StatementBlockSymbol>(foreign, "x", SourceLocation{},
                                                              StatementBlockKind::Sequential,
                                                              VariableLifetime::Static);
    state.blocks = {foreignBlock};
    CHECK_FALSE(StatementBlockSnapshotAccess::restore(destination, state));
    CHECK_FALSE(StatementBlockSnapshotAccess::capture(destination, *foreignBlock));
    state.blocks.clear();
    state.blockKind = StatementBlockKind(255);
    CHECK_FALSE(StatementBlockSnapshotAccess::restore(destination, state));
    state.blockKind = StatementBlockKind::Sequential;
    state.defaultLifetime = VariableLifetime(255);
    CHECK_FALSE(StatementBlockSnapshotAccess::restore(destination, state));
    state.defaultLifetime = VariableLifetime::Static;
    auto wrongSyntax = SyntaxTree::fromText("int value;");
    state.common.syntax = &wrongSyntax->root();
    CHECK_FALSE(StatementBlockSnapshotAccess::restore(destination, state));
}

TEST_CASE("Nested statement block bytes preserve deferred function body construction", "[slcu]") {
    auto tree = SyntaxTree::fromText(
        "function void f; begin : outer begin : inner ; end end endfunction");
    REQUIRE(tree->diagnostics().empty());
    SubroutineSnapshot functionState;
    DeclaredTypeSnapshot returnState;
    ScopeSnapshot functionScope, outerScope, innerScope;
    std::vector<std::string> strings;
    std::vector<SourceLocation> locations;
    std::vector<const SyntaxNode*> syntaxNodes;
    std::vector<byte> outerBytes, innerBytes;
    const Symbol* oldOuter;
    const Symbol* oldInner;
    StatementKind bodyKind;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto function = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(function);
        auto captured = SubroutineSnapshotAccess::capture(producer,
                                                          function->as<SubroutineSymbol>());
        REQUIRE(captured);
        functionState = *captured;
        REQUIRE(functionState.blocks.size() == 1);
        auto outer = functionState.blocks[0];
        auto state = StatementBlockSnapshotAccess::capture(producer, *outer);
        REQUIRE(state);
        REQUIRE(state->blocks.size() == 1);
        auto inner = state->blocks[0];
        oldOuter = outer;
        oldInner = inner;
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
            REQUIRE(&value == inner);
            return localReference(ObjectId{3});
        };
        auto statement = [](const Statement&) -> nonstd::expected<Reference, std::string> {
            FAIL("body must stay pending");
            return Reference{};
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        auto outerPayload = captureStatementBlock(producer, *outer, context, statement);
        auto innerPayload = captureStatementBlock(producer, *inner, context, statement);
        REQUIRE(outerPayload);
        REQUIRE(innerPayload);
        CHECK(outerPayload->statement.tag == ReferenceTag::Null);
        CHECK(innerPayload->statement.tag == ReferenceTag::Null);
        outerBytes = *encodeStatementBlockPayload(*outerPayload);
        innerBytes = *encodeStatementBlockPayload(*innerPayload);
        functionScope = ScopeSnapshotAccess::capture(function->as<SubroutineSymbol>());
        outerScope = ScopeSnapshotAccess::capture(*outer);
        innerScope = ScopeSnapshotAccess::capture(*inner);
        auto declared = DeclaredTypeSnapshotAccess::capture(
            function->as<SubroutineSymbol>().declaredReturnType);
        REQUIRE(declared);
        returnState = *declared;
        CHECK(returnState.type == &producer.getVoidType());
        bodyKind = function->as<SubroutineSymbol>().getBody().kind;
        CHECK_FALSE(function->as<SubroutineSymbol>().getBody().bad());
    }
    Compilation destination;
    const StatementBlockSymbol* inner = nullptr;
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        return strings.at(size_t(id.value - 1));
    };
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        return locations.at(size_t(id.value - 1));
    };
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        return syntaxNodes.at(size_t(id.value - 1));
    };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref == localReference(ObjectId{3}) ? inner : nullptr;
    };
    auto statement = [](const Reference&) -> const Statement* { return nullptr; };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto innerPayload = decodeStatementBlockPayload(innerBytes);
    REQUIRE(innerPayload);
    auto innerState = decodeStatementBlockSnapshot(*innerPayload, context, statement);
    REQUIRE(innerState);
    auto restoredInner = StatementBlockSnapshotAccess::restore(destination, *innerState);
    REQUIRE(restoredInner);
    inner = *restoredInner;
    auto outerPayload = decodeStatementBlockPayload(outerBytes);
    REQUIRE(outerPayload);
    auto outerState = decodeStatementBlockSnapshot(*outerPayload, context, statement);
    REQUIRE(outerState);
    auto outer = StatementBlockSnapshotAccess::restore(destination, *outerState);
    REQUIRE(outer);
    functionState.blocks = {*outer};
    auto function = SubroutineSnapshotAccess::restore(destination, functionState);
    REQUIRE(function);
    returnState.parent = *function;
    returnState.type = &destination.getVoidType();
    REQUIRE(DeclaredTypeSnapshotAccess::restore((*function)->declaredReturnType, returnState));
    auto remap = [&](const Symbol*& symbol) {
        if (symbol == oldOuter)
            symbol = *outer;
        else if (symbol == oldInner)
            symbol = inner;
        else
            FAIL("unexpected member edge");
    };
    for (auto scope : {&functionScope, &outerScope, &innerScope}) {
        for (auto& member : scope->members)
            remap(member.symbol);
        for (auto& entry : scope->names)
            remap(entry.second);
    }
    REQUIRE(ScopeSnapshotAccess::restore(**restoredInner, innerScope));
    REQUIRE(ScopeSnapshotAccess::restore(**outer, outerScope));
    REQUIRE(ScopeSnapshotAccess::restore(**function, functionScope));
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot unitScope;
    unitScope.members = {{*function, 1}};
    unitScope.names = {{"f", *function}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, unitScope));
    CHECK((*outer)->tryGetStatement() == nullptr);
    CHECK(inner->tryGetStatement() == nullptr);
    CHECK((*function)->getBody().kind == bodyKind);
    CHECK_FALSE((*function)->getBody().bad());
    CHECK((*outer)->tryGetStatement() != nullptr);
    CHECK(inner->tryGetStatement() != nullptr);
}
