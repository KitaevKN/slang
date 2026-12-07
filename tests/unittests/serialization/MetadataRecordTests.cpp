// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/MetadataRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Parser metadata binary fields reject truncation and inactive values", "[slcu]") {
    ParserMetadataPayload value;
    value.eofToken = TokenId{UINT64_MAX};
    value.hasBindDirectives = true;
    value.hasDefparams = true;
    value.nodeMeta.push_back({SyntaxId{8}, *WireEnum<TokenKind>::encode(TokenKind::WireKeyword),
                              *WireEnum<TokenKind>::encode(TokenKind::Unknown), true,
                              TimeScale::fromString("10ns/1ps")});
    value.decls = {SyntaxId{9}, SyntaxId{9}};
    value.refs = {SyntaxId{UINT64_MAX}};
    value.enumTypes = {SyntaxId{7}};
    auto bytes = encodeParserMetadata(value);
    REQUIRE(bytes);
    CHECK(bytes->size() == 120);
    CHECK((*bytes)[0] == byte{3});
    CHECK((*bytes)[16] == byte{1});  // node count
    CHECK((*bytes)[24] == byte{8});  // first node ID
    CHECK((*bytes)[40] == byte{1});  // cellDefine
    CHECK((*bytes)[41] == byte{1});  // time scale present
    CHECK((*bytes)[52] == byte{10}); // base magnitude
    auto decoded = decodeParserMetadata(*bytes);
    REQUIRE(decoded);
    CHECK(decoded->nodeMeta[0].timeScale == value.nodeMeta[0].timeScale);
    CHECK(decoded->decls == value.decls);
    CHECK(decoded->refs == value.refs);
    CHECK(decoded->enumTypes == value.enumTypes);
    auto again = encodeParserMetadata(*decoded);
    REQUIRE(again);
    CHECK(*again == *bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateParserMetadataPayload(std::span(*bytes).first(size)));
    CHECK_FALSE(decodeParserMetadata(*bytes, 5)); // six items including EOF
    for (auto offset : {size_t(0), size_t(4), size_t(40), size_t(42), size_t(52)}) {
        auto bad = *bytes;
        bad[offset] = byte{255};
        CHECK_FALSE(validateParserMetadataPayload(bad));
    }
    auto bad = *bytes;
    bad[41] = byte{0}; // absent scale cannot retain nonzero fields
    CHECK_FALSE(validateParserMetadataPayload(bad));
    bad = *bytes;
    bad.push_back(byte{0});
    CHECK_FALSE(validateParserMetadataPayload(bad));
    value.nodeMeta[0].timeScale.reset();
    bytes = encodeParserMetadata(value);
    REQUIRE(bytes);
    CHECK(decodeParserMetadata(*bytes)->nodeMeta[0].timeScale == std::nullopt);
    value.eofToken = {};
    CHECK_FALSE(encodeParserMetadata(value));
}

TEST_CASE("Preprocessor metadata binary payload uses typed shared string IDs", "[slcu]") {
    PreprocessorMetadataPayload value;
    value.definedMacros = {SyntaxId{4}};
    value.includeDirectives = {{SyntaxId{3}, std::string("a\0b", 3), SourceId{5}, true},
                               {SyntaxId{6}, std::string("a\0b", 3), {}, false}};
    value.macroRefs = {{SyntaxId{7}, SyntaxId{4}}, {SyntaxId{8}, SyntaxId{4}}};
    value.sourceBufferIds = {SourceId{5}, SourceId{5}};
    auto intern = [](std::string_view text) -> nonstd::expected<StringId, std::string> {
        CHECK(text == std::string_view("a\0b", 3));
        return StringId{UINT64_MAX};
    };
    auto resolve = [](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (id.value != UINT64_MAX)
            return nonstd::make_unexpected("missing string"s);
        return std::string_view("a\0b", 3);
    };
    auto bytes = encodePreprocessorMetadata(value, intern);
    REQUIRE(bytes);
    CHECK(bytes->size() == 152);
    auto decoded = decodePreprocessorMetadata(*bytes, resolve);
    REQUIRE(decoded);
    CHECK(decoded->includeDirectives[0].path == value.includeDirectives[0].path);
    CHECK(decoded->includeDirectives[0].isSystem);
    CHECK(decoded->includeDirectives[1].buffer == SourceId{});
    CHECK(decoded->sourceBufferIds == value.sourceBufferIds);
    auto again = encodePreprocessorMetadata(*decoded, intern);
    REQUIRE(again);
    CHECK(*again == *bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validatePreprocessorMetadataPayload(std::span(*bytes).first(size)));
    CHECK_FALSE(decodePreprocessorMetadata(*bytes, resolve, 6));
    CHECK_FALSE(decodePreprocessorMetadata(*bytes, resolve, 100, 5));
    for (auto offset : {size_t(48), size_t(49)}) {
        auto bad = *bytes;
        bad[offset] = byte{255};
        CHECK_FALSE(validatePreprocessorMetadataPayload(bad));
    }
    auto bad = *bytes;
    bad[32] = byte{1}; // valid nonzero StringID, but no matching string
    CHECK(validatePreprocessorMetadataPayload(bad));
    CHECK_FALSE(decodePreprocessorMetadata(bad, resolve));
    value.sourceBufferIds[0] = {};
    CHECK_FALSE(encodePreprocessorMetadata(value, intern));
}
