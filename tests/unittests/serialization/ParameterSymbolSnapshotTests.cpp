// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/ParameterSymbolRecords.h"
#include "../../../source/serialization/ParameterSymbolSnapshot.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Parameter symbol records preserve cache flags and validate bounded edges", "[slcu]") {
    ParameterSymbolPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Parameter);
    value.common.name = StringId{1};
    value.declaredType = ObjectId{2};
    value.defaultValSyntax = SyntaxId{3};
    value.value = ValueId{4};
    value.common.attributes = {localReference(ObjectId{5})};
    value.portBackrefs = {localReference(ObjectId{6}), localReference(ObjectId{6})};
    for (uint32_t flags = 0; flags < 64; flags++) {
        value.flags = flags;
        auto bytes = encodeParameterSymbolPayload(value);
        REQUIRE(bytes);
        REQUIRE(validateParameterSymbolPayload(*bytes));
        auto decoded = decodeParameterSymbolPayload(*bytes, {}, 3);
        REQUIRE(decoded);
        CHECK(decoded->common == value.common);
        CHECK(decoded->declaredType == value.declaredType);
        CHECK(decoded->defaultValSyntax == value.defaultValSyntax);
        CHECK(decoded->value == value.value);
        CHECK(decoded->flags == flags);
        CHECK(decoded->portBackrefs == value.portBackrefs);
        CHECK_FALSE(decodeParameterSymbolPayload(*bytes, {}, 2));
        value.value = {};
        CHECK(bool(encodeParameterSymbolPayload(value)) == !(flags & 12));
        value.value = ValueId{4};
    }
    auto bytes = encodeParameterSymbolPayload(value);
    REQUIRE(bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateParameterSymbolPayload(std::span(*bytes).first(size)));
    auto invalid = *bytes;
    invalid.push_back(byte{0});
    CHECK_FALSE(validateParameterSymbolPayload(invalid));
    // The common prefix is length-prefixed; the reserved word follows three IDs
    // and the flags, independently of attribute count.
    auto common = encodeSymbolPayload(value.common);
    REQUIRE(common);
    invalid = *bytes;
    invalid[8 + common->size() + 28] = byte{1};
    CHECK_FALSE(validateParameterSymbolPayload(invalid));
    value.flags = 64;
    CHECK_FALSE(encodeParameterSymbolPayload(value));
    value.flags = 0;
    value.declaredType = {};
    CHECK_FALSE(encodeParameterSymbolPayload(value));
    value.declaredType = ObjectId{2};
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TypeParameter);
    CHECK_FALSE(encodeParameterSymbolPayload(value));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Parameter);
    value.portBackrefs[0] = {};
    CHECK_FALSE(encodeParameterSymbolPayload(value));
    value.portBackrefs[0] = {ReferenceTag::Builtin, RecordDomain::Object, 99};
    const BuiltinReference builtin{RecordDomain::Object, 99};
    bytes = encodeParameterSymbolPayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateParameterSymbolPayload(*bytes));
    CHECK_FALSE(decodeParameterSymbolPayload(*bytes));
    CHECK(decodeParameterSymbolPayload(*bytes, std::span(&builtin, 1)));
    RecordInput input{RecordKind::ParameterSymbol, UINT64_MAX, *bytes};
    auto image = writeRecordTables(std::span(&input, 1), {});
    REQUIRE(image);
    auto table = RecordTableView::read(*image);
    REQUIRE(table);
    auto index = table->find(RecordDomain::Object, UINT64_MAX);
    REQUIRE(index);
    CHECK(table->getRecords()[*index].kind == uint32_t(RecordKind::ParameterSymbol));
    CHECK(decodeParameterSymbolPayload(table->getPayload(*index), std::span(&builtin, 1)));
}

TEST_CASE("Parameter snapshots retain unresolved initialization and default syntax", "[slcu]") {
    auto tree = SyntaxTree::fromText("parameter int P = 7;");
    REQUIRE(tree->diagnostics().empty());
    ParameterSymbolSnapshot saved;
    DeclaredTypeSnapshot declared;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        REQUIRE(source->kind == SymbolKind::Parameter);
        auto& parameter = const_cast<ParameterSymbol&>(source->as<ParameterSymbol>());
        parameter.defaultValSyntax = parameter.getSyntax();
        parameter.setIsFromConfig(true);
        parameter.setIsFromGenvar(true);
        auto snapshot = ParameterSymbolSnapshotAccess::capture(producer, parameter);
        REQUIRE(snapshot);
        saved = *snapshot;
        CHECK(saved.value == nullptr);
        CHECK_FALSE(saved.needsCoercion);
        CHECK_FALSE(saved.fromStringLit);
        auto type = DeclaredTypeSnapshotAccess::capture(*parameter.getDeclaredType());
        REQUIRE(type);
        declared = *type;
        CHECK(declared.type == nullptr);
        CHECK(declared.initializerState == DeclaredTypeSnapshot::InitializerState::Unresolved);
    }
    Compilation destination;
    auto restored = ParameterSymbolSnapshotAccess::restore(destination, saved);
    REQUIRE(restored);
    CHECK((*restored)->name == "P");
    CHECK((*restored)->defaultValSyntax == saved.defaultValSyntax);
    CHECK((*restored)->isLocalParam() == saved.isLocal);
    CHECK((*restored)->isPortParam() == saved.isPort);
    CHECK((*restored)->isFromConfig());
    CHECK((*restored)->isFromGenvar());
    CHECK((*restored)->getParentScope() == nullptr);
    declared.parent = *restored;
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*(*restored)->getDeclaredType(), declared));
    auto stillPending = ParameterSymbolSnapshotAccess::capture(destination, **restored);
    REQUIRE(stillPending);
    CHECK(stillPending->value == nullptr);
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members.push_back({*restored, 1});
    scope.names.emplace_back("P", *restored);
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    CHECK((*restored)->getValue().integer() == SVInt(32, 7, true));
    auto resolved = ParameterSymbolSnapshotAccess::capture(destination, **restored);
    REQUIRE(resolved);
    REQUIRE(resolved->value);
    CHECK_FALSE(resolved->needsCoercion);
}

TEST_CASE("Parameter snapshots defer cached value coercion until the ordinary value query",
          "[slcu]") {
    ParameterSymbolSnapshot saved;
    ConstantValue transferred;
    {
        Compilation producer;
        auto source = producer.emplace<ParameterSymbol>("N", SourceLocation{}, true, true);
        source->setType(producer.getByteType());
        source->setValue(producer, ConstantValue(SVInt(32, 511, false)), true);
        auto snapshot = ParameterSymbolSnapshotAccess::capture(producer, *source);
        REQUIRE(snapshot);
        saved = *snapshot;
        REQUIRE(saved.value);
        CHECK(saved.value->integer().getBitWidth() == 32);
        CHECK(saved.needsCoercion);
        transferred = *saved.value;
    }
    Compilation destination;
    saved.value = destination.allocConstant(std::move(transferred));
    auto restored = ParameterSymbolSnapshotAccess::restore(destination, saved);
    REQUIRE(restored);
    CHECK((*restored)->isLocalParam());
    CHECK((*restored)->isPortParam());
    auto before = ParameterSymbolSnapshotAccess::capture(destination, **restored);
    REQUIRE(before);
    CHECK(before->value == saved.value);
    CHECK(before->needsCoercion);
    CHECK(before->value->integer().getBitWidth() == 32);
    (*restored)->setType(destination.getByteType());
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members.push_back({*restored, 1});
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    auto& value = (*restored)->getValue();
    CHECK(value.integer().getBitWidth() == 8);
    CHECK(value.integer() == SVInt(8, 255, true));
    auto after = ParameterSymbolSnapshotAccess::capture(destination, **restored);
    REQUIRE(after);
    CHECK_FALSE(after->needsCoercion);
    CHECK(after->value == &value);
    CHECK(after->value != saved.value);
}

TEST_CASE("Parameter snapshots retain implicit strings and invalid cached values", "[slcu]") {
    auto tree = SyntaxTree::fromText("parameter P = \"hello\";");
    REQUIRE(tree->diagnostics().empty());
    ParameterSymbolSnapshot saved;
    ConstantValue transferred;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        auto& parameter = source->as<ParameterSymbol>();
        CHECK(parameter.isImplicitString({}));
        auto snapshot = ParameterSymbolSnapshotAccess::capture(producer, parameter);
        REQUIRE(snapshot);
        saved = *snapshot;
        CHECK(saved.fromStringLit);
        REQUIRE(saved.value);
        transferred = *saved.value;
    }
    Compilation destination;
    saved.value = destination.allocConstant(std::move(transferred));
    auto restored = ParameterSymbolSnapshotAccess::restore(destination, saved);
    REQUIRE(restored);
    CHECK(&(*restored)->getValue() == saved.value);
    CHECK((*restored)->isImplicitString({}));
    auto invalid = saved;
    invalid.value = nullptr;
    CHECK_FALSE(ParameterSymbolSnapshotAccess::restore(destination, invalid));
    invalid.fromStringLit = false;
    invalid.needsCoercion = true;
    CHECK_FALSE(ParameterSymbolSnapshotAccess::restore(destination, invalid));
    invalid = saved;
    invalid.defaultValSyntax = &tree->root();
    CHECK_FALSE(ParameterSymbolSnapshotAccess::restore(destination, invalid));
    invalid = saved;
    invalid.common.syntax = &tree->root();
    CHECK_FALSE(ParameterSymbolSnapshotAccess::restore(destination, invalid));
    invalid = saved;
    invalid.fromStringLit = false;
    invalid.value = &ConstantValue::Invalid;
    restored = ParameterSymbolSnapshotAccess::restore(destination, invalid);
    REQUIRE(restored);
    CHECK((*restored)->getValue().bad());
    CHECK((*restored)->isImplicitString({}));
}
