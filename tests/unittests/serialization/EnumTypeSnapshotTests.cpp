// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/EnumTypeSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTContext.h"
#include "slang/ast/symbols/ClassSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Enum type snapshots preserve raw fields without allocating nominal IDs", "[slcu]") {
    auto width = GENERATE(bitwidth_t(0), bitwidth_t(32), SVInt::MAX_BITS);
    auto flags = GENERATE(0u, 1u, 2u, 3u);
    EnumTypeSnapshot state;
    {
        Compilation producer;
        ASTContext context(producer.getRootNoFinalize(), LookupLocation::max);
        auto type = producer.emplace<EnumType>(producer, SourceLocation{}, producer.getIntType(),
                                               context);
        type->name = "saved_enum";
        type->systemId = INT_MAX;
        type->bitWidth = width;
        type->isSigned = flags & 1;
        type->isFourState = flags & 2;
        auto captured = EnumTypeSnapshotAccess::capture(producer, *type);
        REQUIRE(captured);
        CHECK(captured->type.canonical == type);
        state = std::move(*captured);
    }
    Compilation destination;
    CHECK(destination.getNextEnumSystemId() == 1);
    auto allocated = EnumTypeSnapshotAccess::allocate(destination, destination.getIntType());
    REQUIRE(allocated);
    auto& type = **allocated;
    CHECK(type.getParentScope() == nullptr);
    CHECK(type.getFirstMember() == nullptr);
    CHECK(type.systemId == 0);
    state.type.canonical = &type;
    state.baseType = &destination.getIntType();
    REQUIRE(EnumTypeSnapshotAccess::restore(destination, type, state));
    CHECK(destination.getNextEnumSystemId() == 2);
    state.type.common.name.clear();
    auto restored = EnumTypeSnapshotAccess::capture(destination, type);
    REQUIRE(restored);
    CHECK(restored->type.common.name == "saved_enum");
    CHECK(restored->type.canonical == &type);
    CHECK(restored->baseType == &destination.getIntType());
    CHECK(restored->systemId == uint32_t(INT_MAX));
    CHECK(restored->bitWidth == width);
    CHECK(restored->isSigned == bool(flags & 1));
    CHECK(restored->isFourState == bool(flags & 2));
    CHECK_FALSE(EnumTypeSnapshotAccess::restore(destination, type, state));
}

TEST_CASE("Enum type snapshot validation rejects foreign and occupied targets", "[slcu]") {
    Compilation compilation;
    auto allocated = EnumTypeSnapshotAccess::allocate(compilation, compilation.getIntType());
    REQUIRE(allocated);
    auto& type = **allocated;
    EnumTypeSnapshot state;
    state.type.common.kind = SymbolKind::EnumType;
    state.type.canonical = &type;
    state.baseType = &compilation.getIntType();
    state.systemId = 1;
    state.bitWidth = 32;
    auto invalid = state;
    invalid.systemId = 0;
    CHECK_FALSE(EnumTypeSnapshotAccess::restore(compilation, type, invalid));
    invalid.systemId = UINT32_MAX;
    CHECK_FALSE(EnumTypeSnapshotAccess::restore(compilation, type, invalid));
    invalid = state;
    invalid.baseType = &compilation.getByteType();
    CHECK_FALSE(EnumTypeSnapshotAccess::restore(compilation, type, invalid));
    invalid = state;
    invalid.bitWidth = SVInt::MAX_BITS + 1;
    CHECK_FALSE(EnumTypeSnapshotAccess::restore(compilation, type, invalid));
    Compilation foreign;
    auto foreignBase = foreign.emplace<ClassType>(foreign, "foreign", SourceLocation{});
    CHECK_FALSE(EnumTypeSnapshotAccess::allocate(compilation, *foreignBase));
    CHECK_FALSE(EnumTypeSnapshotAccess::capture(foreign, type));
    CHECK_FALSE(EnumTypeSnapshotAccess::restore(foreign, type, state));
    CHECK(type.systemId == 0);
    REQUIRE(EnumTypeSnapshotAccess::restore(compilation, type, state));
    compilation.freeze();
    CHECK_FALSE(EnumTypeSnapshotAccess::allocate(compilation, compilation.getIntType()));
    CHECK_FALSE(EnumTypeSnapshotAccess::restore(compilation, type, state));
}
