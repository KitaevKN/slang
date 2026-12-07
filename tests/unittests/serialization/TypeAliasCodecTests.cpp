// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeCodec.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/SourceGraphCodec.h"
#include "../../../source/serialization/TypeAliasCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Type alias codec restores a deferred typedef and its embedded declared type", "[slcu]") {
    auto tree = SyntaxTree::fromText("typedef int count;");
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> syntaxNodes;
    std::vector<SourceLocation> locations;
    std::vector<byte> aliasBytes, typeBytes;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        REQUIRE(source->kind == SymbolKind::TypeAlias);
        auto& alias = source->as<TypeAliasType>();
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
            REQUIRE(&value == &alias.targetType);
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
        auto payload = captureTypeAlias(producer, alias, {string, location, syntax, symbol}, type);
        REQUIRE(payload);
        auto bytes = encodeTypeAliasPayload(*payload);
        REQUIRE(bytes);
        aliasBytes = std::move(*bytes);
        auto declared = captureDeclaredType(
            alias.targetType, {symbol, type, expression, dimensions, syntax, location, {}});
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
    TypeAliasType* alias = nullptr;
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref.value == 1 ? alias : nullptr;
    };
    auto payload = decodeTypeAliasPayload(aliasBytes);
    REQUIRE(payload);
    auto aliasState = decodeTypeAliasSnapshot(*payload, {string, location, syntax, symbol});
    REQUIRE(aliasState);
    auto restored = TypeAliasSnapshotAccess::restore(destination, *aliasState);
    REQUIRE(restored);
    alias = *restored;
    CHECK(alias->name == "count");
    CHECK(alias->getParentScope() == nullptr);
    auto type = [&](const Reference& ref) -> const DeclaredType* {
        return ref.value == payload->targetType.value ? &alias->targetType : nullptr;
    };
    auto expression = [](const Reference&) -> const Expression* { return nullptr; };
    auto dimensions = [&](const Reference&) -> const VariableDimensions* {
        return &tree->root().as<TypedefDeclarationSyntax>().dimensions;
    };
    auto declared = decodeDeclaredTypePayload(typeBytes);
    REQUIRE(declared);
    auto snapshot = decodeDeclaredTypeSnapshot(
        *declared, {symbol, type, expression, dimensions, syntax, location, {}});
    REQUIRE(snapshot);
    REQUIRE(DeclaredTypeSnapshotAccess::restore(alias->targetType, *snapshot));
    CHECK(DeclaredTypeSnapshotAccess::capture(alias->targetType)->type == nullptr);
    CHECK(DeclaredTypeSnapshotAccess::capture(alias->targetType)->initializer == nullptr);
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members.push_back({alias, 1});
    scope.names.emplace_back("count", alias);
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    CHECK(TypeSnapshotAccess::capture(destination, *alias)->canonical == nullptr);
    CHECK(&alias->getCanonicalType() == &destination.getIntType());
}

TEST_CASE("Type alias records validate framing cache references and embedded ownership", "[slcu]") {
    TypeAliasPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TypeAlias);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.targetType = ObjectId{UINT64_MAX};
    value.canonical = {ReferenceTag::Builtin, RecordDomain::Object, 7};
    value.firstForward = localReference(ObjectId{8});
    value.declaredInterfaceBased = true;
    const BuiltinReference builtin{RecordDomain::Object, 7};
    auto builtins = std::span(&builtin, 1);
    for (auto visibility : {Visibility::Public, Visibility::Protected, Visibility::Local}) {
        value.visibility = *WireEnum<Visibility>::encode(visibility);
        auto bytes = encodeTypeAliasPayload(value, builtins);
        REQUIRE(bytes);
        CHECK(validateTypeAliasPayload(*bytes));
        CHECK_FALSE(decodeTypeAliasPayload(*bytes));
        auto decoded = decodeTypeAliasPayload(*bytes, builtins, 1);
        REQUIRE(decoded);
        CHECK(decoded->common == value.common);
        CHECK(decoded->targetType == value.targetType);
        CHECK(decoded->canonical == value.canonical);
        CHECK(decoded->firstForward == value.firstForward);
        CHECK(decoded->visibility == value.visibility);
        CHECK(decoded->declaredInterfaceBased);
        CHECK_FALSE(decodeTypeAliasPayload(*bytes, builtins, 0));
    }
    auto bytes = encodeTypeAliasPayload(value, builtins);
    REQUIRE(bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateTypeAliasPayload(std::span(*bytes).first(size)));
    auto invalidBytes = *bytes;
    invalidBytes.back() = byte{1};
    CHECK_FALSE(validateTypeAliasPayload(invalidBytes));
    invalidBytes = *bytes;
    invalidBytes[invalidBytes.size() - 4] = byte{2};
    CHECK_FALSE(validateTypeAliasPayload(invalidBytes));
    invalidBytes = *bytes;
    invalidBytes.push_back(byte{0});
    CHECK_FALSE(validateTypeAliasPayload(invalidBytes));
    auto invalid = value;
    invalid.visibility = UINT32_MAX;
    CHECK_FALSE(encodeTypeAliasPayload(invalid, builtins));
    invalid = value;
    invalid.firstForward = value.canonical;
    CHECK_FALSE(encodeTypeAliasPayload(invalid, builtins));
    invalid = value;
    invalid.targetType = {};
    CHECK_FALSE(encodeTypeAliasPayload(invalid, builtins));
    invalid = value;
    invalid.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    CHECK_FALSE(encodeTypeAliasPayload(invalid, builtins));

    DeclaredTypePayload type;
    type.parent = localReference(ObjectId{100});
    auto typeBytes = encodeDeclaredTypePayload(type);
    REQUIRE(typeBytes);
    std::vector<OwnedRecord> records = {{RecordKind::TypeAlias, 100, *bytes},
                                        {RecordKind::DeclaredType, UINT64_MAX, *typeBytes}};
    auto index = [&](const std::vector<OwnedRecord>& input, uint64_t maxOwners = 10,
                     uint64_t maxEntries = 10) {
        std::vector<RecordInput> refs;
        for (auto& record : input)
            refs.push_back({record.kind, record.id, record.payload});
        auto image = writeRecordTables(refs, {});
        REQUIRE(image);
        auto table = RecordTableView::read(*image);
        REQUIRE(table);
        return indexDeclaredTypeOwners(*table, builtins, maxOwners, maxEntries);
    };
    auto groups = index(records, 1, 1);
    REQUIRE(groups);
    REQUIRE(groups->size() == 1);
    CHECK(groups->front().owner == ObjectId{100});
    CHECK(groups->front().declaredType == ObjectId{UINT64_MAX});
    CHECK_FALSE(index(records, 0, 1));
    CHECK_FALSE(index(records, 1, 0));
    records.push_back({RecordKind::DeclaredType, 101, *typeBytes});
    CHECK_FALSE(index(records));
    records.pop_back();
    type.parent = localReference(ObjectId{102});
    records.back().payload = *encodeDeclaredTypePayload(type);
    CHECK_FALSE(index(records));
    records.pop_back();
    CHECK_FALSE(index(records));
}

TEST_CASE("Alias codec resolves cached canonical and forward edges to receiving objects",
          "[slcu]") {
    std::vector<byte> bytes;
    std::string name;
    {
        Compilation producer;
        auto alias = producer.emplace<TypeAliasType>("cached_t", SourceLocation{});
        alias->targetType.setType(producer.getIntType());
        CHECK(&alias->getCanonicalType() == &producer.getIntType());
        auto forward = producer.emplace<ForwardingTypedefSymbol>("cached_t", SourceLocation{},
                                                                 ForwardTypeRestriction::None);
        alias->addForwardDecl(*forward);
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
        auto symbol = [&](const Symbol& input) -> nonstd::expected<Reference, std::string> {
            if (&input == &producer.getIntType())
                return localReference(ObjectId{3});
            REQUIRE(&input == forward);
            return localReference(ObjectId{4});
        };
        auto target = [&](const DeclaredType& input) -> nonstd::expected<Reference, std::string> {
            REQUIRE(&input == &alias->targetType);
            return localReference(ObjectId{2});
        };
        auto value = captureTypeAlias(producer, *alias, {string, location, syntax, symbol}, target);
        REQUIRE(value);
        auto encoded = encodeTypeAliasPayload(*value);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
        CHECK_FALSE(captureTypeAlias(producer, *alias, {string, location, syntax, symbol}, target,
                                     {}, 100, 1));
    }
    Compilation destination;
    auto alias = destination.emplace<TypeAliasType>("", SourceLocation{});
    auto forward = destination.emplace<ForwardingTypedefSymbol>("cached_t", SourceLocation{},
                                                                ForwardTypeRestriction::None);
    auto string = [&](StringId) -> nonstd::expected<std::string_view, std::string> { return name; };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        switch (ref.value) {
            case 1:
                return alias;
            case 3:
                return &destination.getIntType();
            case 4:
                return forward;
            default:
                return nullptr;
        }
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto payload = decodeTypeAliasPayload(bytes);
    REQUIRE(payload);
    auto snapshot = decodeTypeAliasSnapshot(*payload, context);
    REQUIRE(snapshot);
    REQUIRE(TypeAliasSnapshotAccess::restore(destination, *alias, *snapshot));
    name.assign(name.size(), 'x');
    CHECK(alias->name == "cached_t");
    CHECK(alias->getFirstForwardDecl() == forward);
    CHECK(&alias->getCanonicalType() == &destination.getIntType());
    CHECK(DeclaredTypeSnapshotAccess::capture(alias->targetType)->type == nullptr);
    auto invalid = *payload;
    invalid.canonical = localReference(ObjectId{1});
    CHECK_FALSE(decodeTypeAliasSnapshot(invalid, context));
    invalid.canonical = localReference(ObjectId{4});
    CHECK_FALSE(decodeTypeAliasSnapshot(invalid, context));
    invalid.canonical = localReference(ObjectId{99});
    CHECK_FALSE(decodeTypeAliasSnapshot(invalid, context));
    invalid = *payload;
    invalid.firstForward = payload->canonical;
    CHECK_FALSE(decodeTypeAliasSnapshot(invalid, context));
    invalid.firstForward = localReference(ObjectId{99});
    CHECK_FALSE(decodeTypeAliasSnapshot(invalid, context));
}
