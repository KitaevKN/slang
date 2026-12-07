// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ArrayTypeSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/symbols/ClassSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Array type snapshots preserve raw state without resolving element aliases", "[slcu]") {
    auto kind = GENERATE(SymbolKind::PackedArrayType, SymbolKind::FixedSizeUnpackedArrayType,
                         SymbolKind::DynamicArrayType, SymbolKind::DPIOpenArrayType,
                         SymbolKind::AssociativeArrayType, SymbolKind::QueueType);
    using S = ArrayTypeSnapshot;
    ArrayTypeSnapshot state;
    {
        Compilation producer;
        auto element = producer.emplace<TypeAliasType>("Element", SourceLocation{});
        // Resolving this unparented alias would be invalid. Raw allocation must
        // preserve the reference without querying any of its semantic properties.
        auto allocated = ArrayTypeSnapshotAccess::allocate(producer, kind, *element);
        REQUIRE(allocated);
        auto initial = ArrayTypeSnapshotAccess::capture(producer, **allocated);
        REQUIRE(initial);
        state = std::move(*initial);
        state.type.common.name = "saved_array";
        switch (kind) {
            case SymbolKind::PackedArrayType:
                state.state = S::Packed{ConstantRange(11, 0), 12, true, true};
                break;
            case SymbolKind::FixedSizeUnpackedArrayType:
                state.state = S::Fixed{ConstantRange(-3, 7), 352, 352};
                break;
            case SymbolKind::DynamicArrayType:
                state.state = S::Dynamic{};
                break;
            case SymbolKind::DPIOpenArrayType:
                state.state = S::Open{true};
                break;
            case SymbolKind::AssociativeArrayType:
                state.state = S::Associative{&producer.getIntType()};
                break;
            case SymbolKind::QueueType:
                state.state = S::Queue{123};
                break;
            default:
                FAIL("unexpected array kind");
        }
        REQUIRE(ArrayTypeSnapshotAccess::restore(producer, **allocated, state));
        auto saved = ArrayTypeSnapshotAccess::capture(producer, **allocated);
        REQUIRE(saved);
        state = std::move(*saved);
        auto alias = TypeSnapshotAccess::capture(producer, *element);
        REQUIRE(alias);
        CHECK(alias->canonical == nullptr);
    }
    Compilation destination;
    auto element = destination.emplace<TypeAliasType>("Element", SourceLocation{});
    auto allocated = ArrayTypeSnapshotAccess::allocate(destination, kind, *element);
    REQUIRE(allocated);
    state.type.canonical = *allocated;
    state.elementType = element;
    if (kind == SymbolKind::AssociativeArrayType)
        state.state = S::Associative{&destination.getIntType()};
    REQUIRE(ArrayTypeSnapshotAccess::restore(destination, **allocated, state));
    state.type.common.name.clear();
    auto saved = ArrayTypeSnapshotAccess::capture(destination, **allocated);
    REQUIRE(saved);
    CHECK(saved->type.common.name == "saved_array");
    CHECK(saved->type.canonical == *allocated);
    CHECK(saved->elementType == element);
    CHECK(saved->state.index() == state.state.index());
    if (auto packed = std::get_if<S::Packed>(&saved->state)) {
        CHECK(packed->range == ConstantRange(11, 0));
        CHECK(packed->bitWidth == 12);
        CHECK(packed->isSigned);
        CHECK(packed->isFourState);
    }
    if (auto fixed = std::get_if<S::Fixed>(&saved->state)) {
        CHECK(fixed->range == ConstantRange(-3, 7));
        CHECK(fixed->selectableWidth == 352);
        CHECK(fixed->bitstreamWidth == 352);
    }
    if (auto open = std::get_if<S::Open>(&saved->state))
        CHECK(open->isPacked);
    if (auto associative = std::get_if<S::Associative>(&saved->state))
        CHECK(associative->indexType == &destination.getIntType());
    if (auto queue = std::get_if<S::Queue>(&saved->state))
        CHECK(queue->maxBound == 123);
    auto alias = TypeSnapshotAccess::capture(destination, *element);
    REQUIRE(alias);
    CHECK(alias->canonical == nullptr);
    destination.freeze();
    CHECK_FALSE(ArrayTypeSnapshotAccess::allocate(destination, kind, *element));
    CHECK_FALSE(ArrayTypeSnapshotAccess::restore(destination, **allocated, state));
}

TEST_CASE("Array type snapshot validation rejects incompatible native identities", "[slcu]") {
    Compilation compilation;
    auto allocated = ArrayTypeSnapshotAccess::allocate(compilation, SymbolKind::PackedArrayType,
                                                       compilation.getIntType());
    REQUIRE(allocated);
    auto original = ArrayTypeSnapshotAccess::capture(compilation, **allocated);
    REQUIRE(original);
    auto invalid = *original;
    invalid.state = ArrayTypeSnapshot::Dynamic{};
    CHECK_FALSE(ArrayTypeSnapshotAccess::restore(compilation, **allocated, invalid));
    invalid = *original;
    invalid.elementType = &compilation.getByteType();
    CHECK_FALSE(ArrayTypeSnapshotAccess::restore(compilation, **allocated, invalid));
    invalid = *original;
    std::get<ArrayTypeSnapshot::Packed>(invalid.state).bitWidth = SVInt::MAX_BITS + 1;
    CHECK_FALSE(ArrayTypeSnapshotAccess::restore(compilation, **allocated, invalid));
    CHECK_FALSE(ArrayTypeSnapshotAccess::capture(compilation, compilation.getIntType()));
    CHECK_FALSE(ArrayTypeSnapshotAccess::allocate(compilation, SymbolKind::EnumType,
                                                  compilation.getIntType()));
    Compilation foreign;
    auto foreignType = foreign.emplace<ClassType>(foreign, "Foreign", SourceLocation{});
    CHECK_FALSE(
        ArrayTypeSnapshotAccess::allocate(compilation, SymbolKind::DynamicArrayType, *foreignType));
    auto associative = ArrayTypeSnapshotAccess::allocate(compilation,
                                                         SymbolKind::AssociativeArrayType,
                                                         compilation.getIntType());
    REQUIRE(associative);
    auto state = ArrayTypeSnapshotAccess::capture(compilation, **associative);
    REQUIRE(state);
    state->state = ArrayTypeSnapshot::Associative{foreignType};
    CHECK_FALSE(ArrayTypeSnapshotAccess::restore(compilation, **associative, *state));
    state->state = ArrayTypeSnapshot::Associative{};
    REQUIRE(ArrayTypeSnapshotAccess::restore(compilation, **associative, *state));
    CHECK((*associative)->as<AssociativeArrayType>().hasWildcardIndexType());
}
