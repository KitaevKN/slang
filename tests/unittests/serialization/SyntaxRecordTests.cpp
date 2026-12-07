// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SyntaxRecords.h"
#include "../../../source/serialization/SyntaxSnapshot.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;
using namespace slang::syntax;

namespace {
void put(std::vector<byte>& bytes, size_t offset, uint64_t value, size_t width = 8) {
    for (size_t i = 0; i < width; i++)
        bytes[offset + i] = byte((value >> (i * 8)) & 255);
}
} // namespace

TEST_CASE("Syntax record fields retain their boundaries across all concrete kinds", "[slcu]") {
    size_t tested = 0;
    for (auto kind : SyntaxKind_traits::values) {
        auto fields = getSyntaxFields(kind);
        if (kind == SyntaxKind::Unknown) {
            CHECK_FALSE(fields);
            continue;
        }
        REQUIRE(fields);
        tested++;
        for (size_t listSize : {size_t(0), size_t(1), size_t(2), size_t(3)}) {
            SyntaxPayload value;
            value.kind = *WireEnum<SyntaxKind>::encode(kind);
            value.containsEnum = true;
            value.parent = {123};
            uint64_t itemCount = fields->size();
            for (auto& field : *fields) {
                value.fields.emplace_back();
                size_t count = listSize;
                switch (field.kind) {
                    case SyntaxFieldKind::Token:
                    case SyntaxFieldKind::Node:
                        count = 1;
                        break;
                    case SyntaxFieldKind::OptionalNode:
                        count = listSize % 2;
                        break;
                    default:
                        break;
                }
                itemCount += count;
                for (size_t i = 0; i < count; i++) {
                    bool token = field.kind == SyntaxFieldKind::Token ||
                                 field.kind == SyntaxFieldKind::TokenList ||
                                 (field.kind == SyntaxFieldKind::SeparatedList && i % 2);
                    value.fields.back().push_back(
                        {token ? RecordDomain::Token : RecordDomain::Syntax, i + 1});
                }
            }
            REQUIRE(validateSyntaxFields(value));
            auto bytes = encodeSyntax(value);
            REQUIRE(validateSyntaxPayload(bytes));
            auto decoded = decodeSyntax(bytes, itemCount);
            REQUIRE(decoded);
            CHECK(*decoded == value);
            CHECK_FALSE(decodeSyntax(bytes, itemCount - 1));
        }
    }
    CHECK(tested == 532);
    CHECK(getSyntaxSchemaDigest().size() == 64);
}

TEST_CASE("Syntax payload validates independent byte layout and framing", "[slcu]") {
    std::vector<byte> fixture(56);
    // IdentifierName: one declared token field, one reference.
    put(fixture, 0, 226, 4); // IdentifierName schema code, not the C++ ordinal.
    put(fixture, 4, 1, 4);
    put(fixture, 8, 77);
    put(fixture, 16, 1);
    put(fixture, 24, 1);
    put(fixture, 32, 1);
    put(fixture, 40, 3, 1); // RecordDomain::Token wire code.
    put(fixture, 48, 9);
    auto value = decodeSyntax(fixture, 2);
    REQUIRE(value);
    CHECK(value->containsEnum);
    CHECK(value->parent == SyntaxId{77});
    REQUIRE(value->fields.size() == 1);
    REQUIRE(value->fields[0].size() == 1);
    CHECK(value->fields[0][0] == SyntaxElement{RecordDomain::Token, 9});
    CHECK(encodeSyntax(*value) == fixture);
    for (size_t size = 0; size < fixture.size(); size++)
        CHECK_FALSE(validateSyntaxPayload(std::span(fixture).first(size)));
    auto trailing = fixture;
    trailing.push_back(byte{0});
    CHECK_FALSE(validateSyntaxPayload(trailing));
    for (auto [offset, bad] : {std::pair<size_t, uint64_t>{4, 2},
                               {16, 2},
                               {24, UINT64_MAX},
                               {32, 0},
                               {32, UINT64_MAX},
                               {40, 2},
                               {41, 1},
                               {48, 0}}) {
        auto bytes = fixture;
        put(bytes, offset, bad, offset < 8 ? 4 : offset >= 40 && offset < 48 ? 1 : 8);
        CHECK_FALSE(validateSyntaxPayload(bytes));
        CHECK_FALSE(decodeSyntax(bytes));
    }
    auto unknown = fixture;
    put(unknown, 0, *WireEnum<SyntaxKind>::encode(SyntaxKind::Unknown), 4);
    CHECK_FALSE(validateSyntaxPayload(unknown));
    value->fields[0][0].domain = RecordDomain(259);
    CHECK_FALSE(validateSyntaxFields(*value));
    CHECK_FALSE(validateSyntaxPayload(encodeSyntax(*value)));
}

TEST_CASE("Syntax field descriptors retain node type constraints", "[slcu]") {
    auto fields = getSyntaxFields(SyntaxKind::AddExpression);
    REQUIRE(fields);
    REQUIRE(fields->size() == 4);
    CHECK((*fields)[0].name == "left");
    REQUIRE((*fields)[0].acceptsNode);
    CHECK((*fields)[0].acceptsNode(SyntaxKind::IdentifierName));
    CHECK_FALSE((*fields)[0].acceptsNode(SyntaxKind::ModuleDeclaration));
    CHECK((*fields)[1].kind == SyntaxFieldKind::Token);
    CHECK((*fields)[1].acceptsNode == nullptr);
    CHECK((*fields)[2].kind == SyntaxFieldKind::NodeList);
    REQUIRE((*fields)[2].acceptsNode);
    CHECK((*fields)[2].acceptsNode(SyntaxKind::AttributeInstance));
    CHECK_FALSE((*fields)[2].acceptsNode(SyntaxKind::IdentifierName));
}
