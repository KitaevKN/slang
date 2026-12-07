// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ArrayTypeCodec.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/symbols/CompilationUnitSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Array type codecs relocate element canonical and index identities", "[slcu]") {
    auto kind = GENERATE(SymbolKind::PackedArrayType, SymbolKind::FixedSizeUnpackedArrayType,
                         SymbolKind::DynamicArrayType, SymbolKind::DPIOpenArrayType,
                         SymbolKind::AssociativeArrayType, SymbolKind::QueueType);
    ArrayTypePayload payload;
    {
        Compilation producer;
        auto& element = kind == SymbolKind::PackedArrayType ? producer.getLogicType()
                                                            : producer.getIntType();
        Type* original = nullptr;
        switch (kind) {
            case SymbolKind::PackedArrayType:
                original = producer.emplace<PackedArrayType>(element, ConstantRange(7, 0), 8);
                break;
            case SymbolKind::FixedSizeUnpackedArrayType:
                original = producer.emplace<FixedSizeUnpackedArrayType>(element,
                                                                        ConstantRange(-2, 3), 192,
                                                                        192);
                break;
            case SymbolKind::DynamicArrayType:
                original = producer.emplace<DynamicArrayType>(element);
                break;
            case SymbolKind::DPIOpenArrayType:
                original = producer.emplace<DPIOpenArrayType>(element, true);
                break;
            case SymbolKind::AssociativeArrayType:
                original = producer.emplace<AssociativeArrayType>(element,
                                                                  &producer.getStringType());
                break;
            case SymbolKind::QueueType:
                original = producer.emplace<QueueType>(element, 7);
                break;
            default:
                FAIL("unexpected array kind");
        }
        REQUIRE(original);
        original->name = "array";
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            return StringId{1};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            return nonstd::make_unexpected("unexpected array syntax"s);
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            if (&value == original)
                return localReference(ObjectId{1});
            if (&value == &element)
                return localReference(ObjectId{2});
            if (&value == &producer.getStringType())
                return localReference(ObjectId{3});
            return nonstd::make_unexpected("unexpected array symbol"s);
        };
        auto captured = captureArrayType(producer, *original, {string, location, syntax, symbol});
        REQUIRE(captured);
        auto bytes = encodeArrayTypePayload(*captured);
        REQUIRE(bytes);
        auto decoded = decodeArrayTypePayload(*bytes, kind);
        REQUIRE(decoded);
        payload = std::move(*decoded);
    }
    Compilation destination;
    auto& element = kind == SymbolKind::PackedArrayType ? destination.getLogicType()
                                                        : destination.getIntType();
    auto allocated = ArrayTypeSnapshotAccess::allocate(destination, kind, element);
    REQUIRE(allocated);
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        return "array";
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    uint64_t wrongId = 0;
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref.value == wrongId)
            return &destination.getRootNoFinalize();
        if (ref == localReference(ObjectId{1}))
            return *allocated;
        if (ref == localReference(ObjectId{2}))
            return &element;
        if (ref == localReference(ObjectId{3}))
            return &destination.getStringType();
        return nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    for (auto id : {1u, 2u, 3u}) {
        if (id == 3 && kind != SymbolKind::AssociativeArrayType)
            continue;
        wrongId = id;
        CHECK_FALSE(decodeArrayTypeSnapshot(payload, context));
    }
    wrongId = 0;
    auto state = decodeArrayTypeSnapshot(payload, context);
    REQUIRE(state);
    CHECK(state->type.canonical == *allocated);
    CHECK(state->elementType == &element);
    REQUIRE(ArrayTypeSnapshotAccess::restore(destination, **allocated, *state));
    CHECK((*allocated)->name == "array");
    if (kind == SymbolKind::AssociativeArrayType)
        CHECK((*allocated)->as<AssociativeArrayType>().indexType == &destination.getStringType());
}
