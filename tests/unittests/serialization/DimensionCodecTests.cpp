// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DimensionCodec.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Dimension container anchors preserve the restored syntax field identity", "[slcu]") {
    auto tree = SyntaxTree::fromText("int data [2][3];");
    auto& declaration = tree->root().as<DataDeclarationSyntax>();
    auto& declarator = *declaration.declarators[0];
    auto& dimensions = declarator.dimensions;
    auto anchor = findSyntaxContainer(declarator, &dimensions);
    REQUIRE(anchor);
    CHECK(getDimensionField(declarator, anchor->field) == &dimensions);
    CHECK(getDimensionField(declarator, UINT32_MAX) == nullptr);
    CHECK_FALSE(findSyntaxContainer(declarator, &declaration));
    auto captured = captureDimensions(
        dimensions, anchor, [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
            CHECK(&node == &declarator);
            return SyntaxId{7};
        });
    REQUIRE(captured);
    CHECK(captured->elements.empty());
    auto bytes = encodeDimensionPayload(*captured);
    REQUIRE(bytes);
    REQUIRE(bytes->size() == 24);
    auto decoded = decodeDimensionPayload(*bytes, 0);
    REQUIRE(decoded);
    CHECK(*decoded == *captured);
    BumpAllocator alloc;
    // The syntax restore layer supplies a new node; its embedded field is the
    // exact referent, without allocating a second dimension container.
    auto copy = alloc.emplace<DeclaratorSyntax>(declarator.name, dimensions,
                                                declarator.initializer);
    auto resolve = [&](SyntaxId id) -> SyntaxNode* { return id.value == 7 ? copy : nullptr; };
    auto restored = restoreDimensions(alloc, *decoded, resolve);
    REQUIRE(restored);
    CHECK(*restored == &copy->dimensions);
    CHECK(*restored != &dimensions);
    CHECK((*restored)->size() == 2);
    decoded->field = UINT32_MAX;
    CHECK_FALSE(restoreDimensions(alloc, *decoded, resolve));
    decoded->field = 0;
    CHECK_FALSE(restoreDimensions(alloc, *decoded, resolve));
}

TEST_CASE("Owned dimension containers preserve ordering and validate element kinds", "[slcu]") {
    auto tree = SyntaxTree::fromText("int data [2][3];");
    auto& declarator = *tree->root().as<DataDeclarationSyntax>().declarators[0];
    auto& dimensions = declarator.dimensions;
    auto captured = captureDimensions(
        dimensions, {}, [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
            return SyntaxId{&node == dimensions[0] ? uint64_t(1) : uint64_t(2)};
        });
    REQUIRE(captured);
    CHECK(captured->storage == DimensionPayload::Storage::Owned);
    auto bytes = encodeDimensionPayload(*captured);
    REQUIRE(bytes);
    CHECK_FALSE(decodeDimensionPayload(*bytes, 1));
    auto decoded = decodeDimensionPayload(*bytes, 2);
    REQUIRE(decoded);
    BumpAllocator alloc;
    auto resolve = [&](SyntaxId id) -> SyntaxNode* {
        if (id.value >= 1 && id.value <= 2)
            return dimensions[size_t(id.value - 1)];
        return &declarator;
    };
    auto restored = restoreDimensions(alloc, *decoded, resolve);
    REQUIRE(restored);
    CHECK(*restored != &dimensions);
    REQUIRE((*restored)->size() == 2);
    CHECK((**restored)[0] == dimensions[0]);
    CHECK((**restored)[1] == dimensions[1]);
    decoded->elements[1].value = 999;
    CHECK_FALSE(restoreDimensions(alloc, *decoded, resolve));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateDimensionPayload(std::span(*bytes).first(size)));
    for (size_t offset : {size_t(0), size_t(1), size_t(4), size_t(8)}) {
        auto invalid = *bytes;
        invalid[offset] = byte{0xff};
        CHECK_FALSE(validateDimensionPayload(invalid));
    }
    auto empty = restoreDimensions(alloc, {}, resolve, 0);
    REQUIRE(empty);
    CHECK((*empty)->empty());
    DimensionPayload field;
    field.storage = DimensionPayload::Storage::SyntaxField;
    CHECK_FALSE(encodeDimensionPayload(field));
}
