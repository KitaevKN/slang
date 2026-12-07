// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ClassPropertyCodec.h"
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeCodec.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/SourceGraphCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/PortSymbols.h"
#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Class property records validate framing flags identity and bounded port edges",
          "[slcu]") {
    ClassPropertyPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::ClassProperty);
    value.common.name = StringId{1};
    value.declaredType = ObjectId{2};
    value.visibility = 2;
    value.randMode = 3;
    value.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Automatic);
    value.flags = 63;
    value.portBackrefs = {localReference(ObjectId{3}), localReference(ObjectId{4})};
    auto bytes = encodeClassPropertyPayload(value);
    REQUIRE(bytes);
    CHECK(validateClassPropertyPayload(*bytes));
    auto decoded = decodeClassPropertyPayload(*bytes, {}, 2);
    REQUIRE(decoded);
    CHECK(decoded->declaredType == value.declaredType);
    CHECK(decoded->flags == value.flags);
    CHECK(decoded->lifetime == value.lifetime);
    CHECK(decoded->visibility == value.visibility);
    CHECK(decoded->randMode == value.randMode);
    auto valid = value;
    for (auto field : {&value.visibility, &value.randMode}) {
        auto saved = *field;
        *field = UINT32_MAX;
        CHECK_FALSE(encodeClassPropertyPayload(value));
        *field = saved;
    }
    for (uint32_t visibility = 1; visibility <= 3; visibility++) {
        for (uint32_t mode = 1; mode <= 3; mode++) {
            value.visibility = visibility;
            value.randMode = mode;
            auto encoded = encodeClassPropertyPayload(value);
            REQUIRE(encoded);
            auto restored = decodeClassPropertyPayload(*encoded);
            REQUIRE(restored);
            CHECK(restored->visibility == visibility);
            CHECK(restored->randMode == mode);
        }
    }
    value = valid;
    CHECK(decoded->portBackrefs == value.portBackrefs);
    CHECK_FALSE(decodeClassPropertyPayload(*bytes, {}, 1));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateClassPropertyPayload(std::span(*bytes).first(size)));
    auto trailing = *bytes;
    trailing.push_back(byte{0});
    CHECK_FALSE(validateClassPropertyPayload(trailing));
    value.flags = 64;
    CHECK_FALSE(encodeClassPropertyPayload(value));
    value.flags = 0;
    value.lifetime = UINT32_MAX;
    CHECK_FALSE(encodeClassPropertyPayload(value));
    value.lifetime = 1;
    value.declaredType = {};
    CHECK_FALSE(encodeClassPropertyPayload(value));
    value.declaredType = ObjectId{2};
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::FormalArgument);
    CHECK_FALSE(encodeClassPropertyPayload(value));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::ClassProperty);
    value.portBackrefs[0] = {};
    CHECK_FALSE(encodeClassPropertyPayload(value));
    value.portBackrefs[0] = {ReferenceTag::Builtin, RecordDomain::Object, 99};
    const BuiltinReference builtin{RecordDomain::Object, 99};
    bytes = encodeClassPropertyPayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateClassPropertyPayload(*bytes));
    CHECK_FALSE(decodeClassPropertyPayload(*bytes));
    CHECK(decodeClassPropertyPayload(*bytes, std::span(&builtin, 1)));
}

TEST_CASE("Class property restore preserves deferred type and initializer in the embedded object",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("class C; rand int count = 7; endclass");
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> syntaxNodes;
    std::vector<SourceLocation> locations;
    std::vector<byte> variableBytes, typeBytes;
    const VariableDimensions* savedDimensions = nullptr;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto classSymbol = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(classSymbol);
        auto source = classSymbol->as<Scope>().getUnelaboratedNameMap().at("count");
        REQUIRE(source);
        REQUIRE(source->kind == SymbolKind::ClassProperty);
        auto& variable = const_cast<ClassPropertySymbol&>(source->as<ClassPropertySymbol>());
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
            [&](const VariableDimensions& dimensions) -> nonstd::expected<Reference, std::string> {
            savedDimensions = &dimensions;
            return localReference(ObjectId{3});
        };
        auto payload = captureClassProperty(producer, variable, {string, location, syntax, symbol},
                                            type);
        REQUIRE(payload);
        auto bytes = encodeClassPropertyPayload(*payload);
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
    ClassPropertySymbol* variable = nullptr;
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref.value == 1 ? variable : nullptr;
    };
    auto payload = decodeClassPropertyPayload(variableBytes);
    REQUIRE(payload);
    auto restored = restoreClassProperty(destination, *payload, {string, location, syntax, symbol});
    REQUIRE(restored);
    variable = *restored;
    CHECK(variable->name == "count");
    CHECK(variable->randMode == RandMode::Rand);
    CHECK(variable->visibility == Visibility::Public);
    CHECK(variable->flags.has(VariableFlags::CompilerGenerated));
    CHECK(variable->getParentScope() == nullptr);
    auto type = [&](const Reference& ref) -> const DeclaredType* {
        return ref.value == payload->declaredType.value ? variable->getDeclaredType().get()
                                                        : nullptr;
    };
    auto expression = [](const Reference&) -> const Expression* { return nullptr; };
    auto dimensions = [&](const Reference&) -> const VariableDimensions* {
        return savedDimensions;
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
    auto classType = destination.emplace<ClassType>(destination, "C", SourceLocation{});
    ScopeSnapshot scope;
    scope.members.push_back({variable, 1});
    scope.names.emplace_back("count", variable);
    REQUIRE(ScopeSnapshotAccess::restore(*classType, scope));
    ScopeSnapshot unitScope;
    unitScope.members = {{classType, 1}};
    unitScope.names.emplace_back("C", classType);
    REQUIRE(ScopeSnapshotAccess::restore(**unit, unitScope));
    // Normal lazy binding is allowed only after the checkpoint has been restored.
    CHECK(variable->getType().getBitWidth() == 32);
    REQUIRE(variable->getInitializer());
    CHECK(variable->getInitializer()->kind == ExpressionKind::IntegerLiteral);
}

TEST_CASE("Class property indexing validates both directions of embedded declared type ownership",
          "[slcu]") {
    ClassPropertyPayload variable;
    variable.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::ClassProperty);
    variable.common.name = StringId{1};
    variable.declaredType = ObjectId{UINT64_MAX};
    variable.visibility = 1;
    variable.randMode = 1;
    variable.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Static);
    DeclaredTypePayload type;
    type.parent = localReference(ObjectId{100});
    auto variableBytes = encodeClassPropertyPayload(variable);
    auto typeBytes = encodeDeclaredTypePayload(type);
    REQUIRE(variableBytes);
    REQUIRE(typeBytes);
    std::vector<OwnedRecord> records = {{RecordKind::StringBytes, 1, encodeString("v")},
                                        {RecordKind::DeclaredType, UINT64_MAX, *typeBytes},
                                        {RecordKind::ClassProperty, 100, *variableBytes}};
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
    invalid[1] = {RecordKind::ClassProperty, UINT64_MAX, *variableBytes};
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
    invalid.push_back({RecordKind::ClassProperty, 102, *variableBytes});
    CHECK_FALSE(index(invalid));

    variable.common.attributes.push_back(localReference(ObjectId{300}));
    records[2].payload = *encodeClassPropertyPayload(variable);
    CHECK(index(records, 1, 1));
    CHECK_FALSE(index(records, 1, 0));
    variable.declaredType = ObjectId{200};
    type.parent = localReference(ObjectId{201});
    records.push_back({RecordKind::ClassProperty, 201, *encodeClassPropertyPayload(variable)});
    records.push_back({RecordKind::DeclaredType, 200, *encodeDeclaredTypePayload(type)});
    CHECK(index(records, 2, 2));
    CHECK_FALSE(index(records, 2, 1));
    CHECK_FALSE(index(records, 1, 2));
}
