// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeCodec.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/SourceGraphCodec.h"
#include "../../../source/serialization/VariableCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/PortSymbols.h"
#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Variable records validate framing flags identity and bounded port edges", "[slcu]") {
    VariablePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    value.common.name = StringId{1};
    value.declaredType = ObjectId{2};
    value.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Automatic);
    value.flags = 63;
    value.portBackrefs = {localReference(ObjectId{3}), localReference(ObjectId{4})};
    auto bytes = encodeVariablePayload(value);
    REQUIRE(bytes);
    CHECK(validateVariablePayload(*bytes));
    auto decoded = decodeVariablePayload(*bytes, {}, 2);
    REQUIRE(decoded);
    CHECK(decoded->declaredType == value.declaredType);
    CHECK(decoded->flags == value.flags);
    CHECK(decoded->lifetime == value.lifetime);
    CHECK(decoded->portBackrefs == value.portBackrefs);
    CHECK_FALSE(decodeVariablePayload(*bytes, {}, 1));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateVariablePayload(std::span(*bytes).first(size)));
    auto trailing = *bytes;
    trailing.push_back(byte{0});
    CHECK_FALSE(validateVariablePayload(trailing));
    value.flags = 64;
    CHECK_FALSE(encodeVariablePayload(value));
    value.flags = 0;
    value.lifetime = UINT32_MAX;
    CHECK_FALSE(encodeVariablePayload(value));
    value.lifetime = 1;
    value.declaredType = {};
    CHECK_FALSE(encodeVariablePayload(value));
    value.declaredType = ObjectId{2};
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::FormalArgument);
    CHECK_FALSE(encodeVariablePayload(value));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    value.portBackrefs[0] = {};
    CHECK_FALSE(encodeVariablePayload(value));
    value.portBackrefs[0] = {ReferenceTag::Builtin, RecordDomain::Object, 99};
    const BuiltinReference builtin{RecordDomain::Object, 99};
    bytes = encodeVariablePayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateVariablePayload(*bytes));
    CHECK_FALSE(decodeVariablePayload(*bytes));
    CHECK(decodeVariablePayload(*bytes, std::span(&builtin, 1)));
}

TEST_CASE("Variable restore preserves deferred type and initializer in the embedded object",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("const int count = 7;");
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> syntaxNodes;
    std::vector<SourceLocation> locations;
    std::vector<byte> variableBytes, typeBytes;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        REQUIRE(source->kind == SymbolKind::Variable);
        auto& variable = const_cast<VariableSymbol&>(source->as<VariableSymbol>());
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
        auto payload = captureVariable(producer, variable, {string, location, syntax, symbol},
                                       type);
        REQUIRE(payload);
        auto bytes = encodeVariablePayload(*payload);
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
    VariableSymbol* variable = nullptr;
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref.value == 1 ? variable : nullptr;
    };
    auto payload = decodeVariablePayload(variableBytes);
    REQUIRE(payload);
    auto restored = restoreVariable(destination, *payload, {string, location, syntax, symbol});
    REQUIRE(restored);
    variable = *restored;
    CHECK(variable->name == "count");
    CHECK(variable->flags.has(VariableFlags::Const));
    CHECK(variable->flags.has(VariableFlags::CompilerGenerated));
    CHECK(variable->getParentScope() == nullptr);
    auto type = [&](const Reference& ref) -> const DeclaredType* {
        return ref.value == payload->declaredType.value ? variable->getDeclaredType().get()
                                                        : nullptr;
    };
    auto expression = [](const Reference&) -> const Expression* { return nullptr; };
    auto dimensions = [&](const Reference&) -> const VariableDimensions* {
        return &tree->root().as<DataDeclarationSyntax>().declarators[0]->dimensions;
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
    // Normal lazy binding is allowed only after the checkpoint has been restored.
    CHECK(variable->getType().getBitWidth() == 32);
    REQUIRE(variable->getInitializer());
    CHECK(variable->getInitializer()->kind == ExpressionKind::IntegerLiteral);
}

TEST_CASE("Variable port fixups validate all targets before preserving list order", "[slcu]") {
    Compilation compilation;
    auto unit = CompilationUnitSnapshotAccess::restore(compilation, compilation.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    auto variable = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                        VariableLifetime::Static);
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
}

TEST_CASE("Variable indexing validates both directions of embedded declared type ownership",
          "[slcu]") {
    VariablePayload variable;
    variable.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    variable.common.name = StringId{1};
    variable.declaredType = ObjectId{UINT64_MAX};
    variable.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Static);
    DeclaredTypePayload type;
    type.parent = localReference(ObjectId{100});
    auto variableBytes = encodeVariablePayload(variable);
    auto typeBytes = encodeDeclaredTypePayload(type);
    REQUIRE(variableBytes);
    REQUIRE(typeBytes);
    std::vector<OwnedRecord> records = {{RecordKind::StringBytes, 1, encodeString("v")},
                                        {RecordKind::DeclaredType, UINT64_MAX, *typeBytes},
                                        {RecordKind::Variable, 100, *variableBytes}};
    auto index = [&](const std::vector<OwnedRecord>& input, uint64_t maxVariables = 100,
                     uint64_t maxEntries = 100)
        -> nonstd::expected<std::vector<DeclaredTypeOwnerGroup>, std::string> {
        std::vector<RecordInput> refs;
        for (auto& record : input)
            refs.push_back({record.kind, record.id, record.payload});
        auto bytes = writeRecordTables(refs, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        auto result = indexDeclaredTypeOwners(*view, {}, maxVariables, maxEntries);
        if (result) {
            for (auto& group : *result) {
                CHECK(view->getRecords()[group.ownerRecord].id == group.owner.value);
                CHECK(view->getRecords()[group.declaredTypeRecord].id == group.declaredType.value);
            }
        }
        return result;
    };
    auto groups = index(records);
    REQUIRE(groups);
    REQUIRE(groups->size() == 1);
    CHECK(groups->front().owner.value == 100);
    CHECK(groups->front().declaredType.value == UINT64_MAX);
    CHECK_FALSE(index(records, 0));
    CHECK(index(records, 1, 0));
    auto invalid = records;
    invalid.erase(invalid.begin() + 1);
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid[1] = {RecordKind::Variable, UINT64_MAX, *variableBytes};
    CHECK_FALSE(index(invalid));
    invalid = records;
    type.parent = localReference(ObjectId{99});
    invalid[1].payload = *encodeDeclaredTypePayload(type);
    CHECK_FALSE(index(invalid));
    type.parent = localReference(ObjectId{100});
    invalid = records;
    invalid.push_back({RecordKind::DeclaredType, 101, *encodeDeclaredTypePayload(type)});
    CHECK_FALSE(index(invalid));
    invalid = records;
    invalid.push_back({RecordKind::Variable, 102, *variableBytes});
    CHECK_FALSE(index(invalid));

    variable.common.attributes.push_back(localReference(ObjectId{300}));
    records[2].payload = *encodeVariablePayload(variable);
    CHECK(index(records, 1, 1));
    CHECK_FALSE(index(records, 1, 0));
    variable.declaredType = ObjectId{200};
    type.parent = localReference(ObjectId{201});
    records.push_back({RecordKind::Variable, 201, *encodeVariablePayload(variable)});
    records.push_back({RecordKind::DeclaredType, 200, *encodeDeclaredTypePayload(type)});
    CHECK(index(records, 2, 2));
    CHECK_FALSE(index(records, 2, 1));
    CHECK_FALSE(index(records, 1, 2));
}
