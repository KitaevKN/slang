// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/StructUnionTypeGraph.h"
#include "../../../source/serialization/StructUnionTypeSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTContext.h"
#include "slang/ast/symbols/VariableSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Struct and union snapshots restore native fields without allocating nominal IDs",
          "[slcu]") {
    auto kind = GENERATE(SymbolKind::PackedStructType, SymbolKind::UnpackedStructType,
                         SymbolKind::PackedUnionType, SymbolKind::UnpackedUnionType);
    StructUnionTypeSnapshot snapshot;
    {
        Compilation producer;
        ASTContext context(producer.getRootNoFinalize(), LookupLocation::max);
        Type* type = nullptr;
        switch (kind) {
            case SymbolKind::PackedStructType:
                type = producer.emplace<PackedStructType>(producer, true, SourceLocation{},
                                                          context);
                break;
            case SymbolKind::UnpackedStructType:
                type = producer.emplace<UnpackedStructType>(producer, SourceLocation{}, context);
                break;
            case SymbolKind::PackedUnionType: {
                auto aggregate = producer.emplace<PackedUnionType>(producer, true, true, false,
                                                                   SourceLocation{}, context);
                aggregate->tagBits = 2;
                type = aggregate;
                break;
            }
            case SymbolKind::UnpackedUnionType:
                type = producer.emplace<UnpackedUnionType>(producer, true, SourceLocation{},
                                                           context);
                break;
            default:
                FAIL("unexpected aggregate kind");
        }
        if (auto integral = type->as_if<IntegralType>()) {
            integral->bitWidth = 19;
            integral->isFourState = true;
        }
        else {
            const FieldSymbol* fields[]{producer.emplace<FieldSymbol>("x", SourceLocation{}, 0, 0),
                                        producer.emplace<FieldSymbol>("y", SourceLocation{}, 4, 1)};
            auto setFields = [&](auto& aggregate) {
                aggregate.selectableWidth = 17;
                aggregate.bitstreamWidth = 19;
                aggregate.fields = producer.copyFrom(std::span<const FieldSymbol* const>(fields));
            };
            if (kind == SymbolKind::UnpackedStructType)
                setFields(type->as<UnpackedStructType>());
            else
                setFields(type->as<UnpackedUnionType>());
        }
        auto captured = StructUnionTypeSnapshotAccess::capture(producer, *type);
        REQUIRE(captured);
        snapshot = std::move(*captured);
        CHECK(snapshot.systemId == 1);
    }
    Compilation destination;
    auto allocated = StructUnionTypeSnapshotAccess::allocate(destination, kind);
    REQUIRE(allocated);
    auto type = *allocated;
    snapshot.type.canonical = type;
    if (auto state = std::get_if<StructUnionTypeSnapshot::Unpacked>(&snapshot.state)) {
        REQUIRE(state->fields.size() == 2);
        state->fields = {destination.emplace<FieldSymbol>("x", SourceLocation{}, 0, 0),
                         destination.emplace<FieldSymbol>("y", SourceLocation{}, 4, 1)};
    }
    REQUIRE(StructUnionTypeSnapshotAccess::restore(destination, *type, snapshot));
    CHECK_FALSE(StructUnionTypeSnapshotAccess::restore(destination, *type, snapshot));
    CHECK(type->getParentScope() == nullptr);
    REQUIRE(type->as_if<Scope>());
    CHECK(type->as<Scope>().getFirstMember() == nullptr);
    auto captured = StructUnionTypeSnapshotAccess::capture(destination, *type);
    REQUIRE(captured);
    CHECK(captured->systemId == 1);
    if (auto packed = std::get_if<StructUnionTypeSnapshot::Packed>(&captured->state)) {
        CHECK(packed->bitWidth == 19);
        CHECK(packed->isSigned);
        CHECK(packed->isFourState);
        CHECK(packed->isTagged == (kind == SymbolKind::PackedUnionType));
        CHECK(packed->tagBits == (kind == SymbolKind::PackedUnionType ? 2 : 0));
    }
    else {
        auto& unpacked = std::get<StructUnionTypeSnapshot::Unpacked>(captured->state);
        CHECK(unpacked.selectableWidth == 17);
        CHECK(unpacked.bitstreamWidth == 19);
        CHECK(unpacked.isTagged == (kind == SymbolKind::UnpackedUnionType));
        REQUIRE(unpacked.fields.size() == 2);
        CHECK(unpacked.fields[1]->name == "y");
    }
    auto counters = CompilationRegistrationSnapshotAccess::captureTypeState(destination);
    REQUIRE(counters);
    CHECK(*counters == CompilationTypeState{});
    if (auto state = std::get_if<StructUnionTypeSnapshot::Unpacked>(&snapshot.state)) {
        CHECK_FALSE(validateStructUnionMembers(*type));
        auto scope = ScopeSnapshotAccess::getScope(*type);
        REQUIRE(scope);
        ScopeSnapshot members;
        for (size_t i = 0; i < state->fields.size(); i++)
            members.members.push_back({state->fields[i], uint32_t(i + 1)});
        REQUIRE(ScopeSnapshotAccess::restore(*scope, members));
        CHECK(validateStructUnionMembers(*type, 2));
        CHECK_FALSE(validateStructUnionMembers(*type, 1));
        auto field = const_cast<FieldSymbol*>(state->fields[1]);
        field->fieldIndex = 0;
        CHECK_FALSE(validateStructUnionMembers(*type));
        field->fieldIndex = 1;
        CHECK(validateStructUnionMembers(*type));
    }
    else {
        CHECK(validateStructUnionMembers(*type, 0));
    }
    destination.freeze();
    CHECK_FALSE(StructUnionTypeSnapshotAccess::allocate(destination, kind));
}
