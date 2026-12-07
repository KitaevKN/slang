// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SyntaxOptions.h"
#include "../../../source/serialization/SyntaxOptionsRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Syntax options own borrowed strings and preserve ordered configuration", "[slcu]") {
    SyntaxOptions saved;
    int notifications = 0;
    {
        std::string group = "custom_comment_handler_group";
        std::string directive = "custom_translate_off_directive";
        std::string end = "custom_translate_on_directive";
        std::string ignored = "custom_ignored_preprocessor_directive";
        auto observer = [&](BufferID, bool, bool) { notifications++; };
        LexerOptions lexer;
        lexer.maxErrors = 37;
        lexer.languageVersion = LanguageVersion::v1800_2023;
        lexer.enableLegacyProtect = true;
        lexer.allowMacroTrailingSpace = true;
        lexer.commentHandlers[group][directive] = {CommentHandler::TranslateOff, end};
        lexer.commentHandlers["empty"] = {};
        PreprocessorOptions pp;
        pp.maxIncludeDepth = 23;
        pp.languageVersion = LanguageVersion::v1364_2005;
        pp.predefineSource = "test options source";
        pp.predefines = {"X=1", "X=2", "Y"};
        pp.undefines = {"Y", "X"};
        pp.additionalIncludePaths = {"second", "first"};
        pp.ignoreDirectives = {ignored, "another"};
        pp.keywordMapping = {{"*.v", KeywordVersion::v1364_1995},
                             {"*.v", KeywordVersion::v1800_2023}};
        pp.allowMissingProtectedScopeEnd = true;
        pp.bufferChangeCB = observer;
        ParserOptions parser;
        parser.maxRecursionDepth = 51;
        parser.languageVersion = LanguageVersion::v1800_2017;
        auto captured = captureSyntaxOptions(Bag(lexer, pp, parser));
        REQUIRE(captured);
        std::vector<std::string> strings;
        auto bytes = encodeSyntaxOptions(
            *captured, [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
                strings.emplace_back(text);
                return StringId{strings.size()};
            });
        REQUIRE(bytes);
        auto decoded = decodeSyntaxOptions(
            *bytes, [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
                if (!id.value || id.value > strings.size())
                    return nonstd::make_unexpected("missing option string"s);
                return strings[size_t(id.value - 1)];
            });
        REQUIRE(decoded);
        saved = std::move(*decoded);
        CHECK(saved.lexer->commentHandlers[0].name == group);
        CHECK(saved.preprocessor->ignoreDirectives[0] == "another");
    }
    CHECK(notifications == 0);
    BumpAllocator alloc;
    auto restored = restoreSyntaxOptions(alloc, saved);
    REQUIRE(restored);
    saved = {};
    auto lexer = restored->get<LexerOptions>();
    REQUIRE(lexer);
    CHECK(lexer->maxErrors == 37);
    CHECK(lexer->languageVersion == LanguageVersion::v1800_2023);
    CHECK(lexer->enableLegacyProtect);
    CHECK(lexer->allowMacroTrailingSpace);
    auto& handler = lexer->commentHandlers.at("custom_comment_handler_group")
                        .at("custom_translate_off_directive");
    CHECK(handler.kind == CommentHandler::TranslateOff);
    CHECK(handler.endRegion == "custom_translate_on_directive");
    CHECK(lexer->commentHandlers.at("empty").empty());
    auto pp = restored->get<PreprocessorOptions>();
    REQUIRE(pp);
    CHECK(pp->maxIncludeDepth == 23);
    CHECK(pp->languageVersion == LanguageVersion::v1364_2005);
    CHECK(pp->predefineSource == "test options source");
    CHECK(pp->predefines == std::vector<std::string>{"X=1", "X=2", "Y"});
    CHECK(pp->undefines == std::vector<std::string>{"Y", "X"});
    CHECK(pp->additionalIncludePaths == std::vector<std::filesystem::path>{"second", "first"});
    CHECK(pp->ignoreDirectives.contains("custom_ignored_preprocessor_directive"));
    REQUIRE(pp->keywordMapping.size() == 2);
    CHECK(pp->keywordMapping[0].second == KeywordVersion::v1364_1995);
    CHECK(pp->keywordMapping[1].second == KeywordVersion::v1800_2023);
    CHECK(pp->allowMissingProtectedScopeEnd);
    CHECK_FALSE(pp->bufferChangeCB);
    auto parser = restored->get<ParserOptions>();
    REQUIRE(parser);
    CHECK(parser->maxRecursionDepth == 51);
    CHECK(parser->languageVersion == LanguageVersion::v1800_2017);
    CHECK(notifications == 0);
}

TEST_CASE("Syntax options reject malformed enums and maps before arena allocation", "[slcu]") {
    LexerOptions lexer;
    lexer.commentHandlers["g"]["d"] = {CommentHandler::Protect, "end"};
    PreprocessorOptions pp;
    pp.ignoreDirectives = {"x"};
    pp.keywordMapping = {{"*.v", KeywordVersion::v1800_2017}};
    auto saved = captureSyntaxOptions(Bag(lexer, pp, ParserOptions{}));
    REQUIRE(saved);
    BumpAllocator alloc;
    auto initial = alloc.getTotalBytesAllocated();
    auto reject = [&](const SyntaxOptions& bad) {
        auto before = alloc.allocate(1, 1);
        CHECK_FALSE(restoreSyntaxOptions(alloc, bad));
        CHECK(alloc.allocate(1, 1) == before + 1);
        CHECK(alloc.getTotalBytesAllocated() == initial);
    };
    auto bad = *saved;
    bad.lexer->languageVersion = LanguageVersion(255);
    reject(bad);
    bad = *saved;
    bad.lexer->commentHandlers[0].comments[0].kind = 255;
    reject(bad);
    bad = *saved;
    bad.lexer->commentHandlers.push_back(bad.lexer->commentHandlers[0]);
    reject(bad);
    bad = *saved;
    bad.preprocessor->ignoreDirectives.push_back("x");
    reject(bad);
    bad = *saved;
    bad.preprocessor->keywordMapping[0].second = KeywordVersion(255);
    reject(bad);
    bad = *saved;
    bad.parser->languageVersion = LanguageVersion(255);
    reject(bad);
    CHECK_FALSE(restoreSyntaxOptions(alloc, *saved, 0));
    CHECK_FALSE(restoreSyntaxOptions(alloc, *saved, 100, 0));
    CHECK(alloc.getTotalBytesAllocated() == initial);
    auto empty = captureSyntaxOptions(Bag{});
    REQUIRE(empty);
    auto emptyBag = restoreSyntaxOptions(alloc, *empty);
    REQUIRE(emptyBag);
    CHECK(emptyBag->empty());
    CHECK(WireEnum<LanguageVersion>::encode(LanguageVersion::Default) ==
          WireEnum<LanguageVersion>::encode(LanguageVersion::v1800_2017));
    CHECK_FALSE(WireEnum<KeywordVersion>::decode(0));
    CHECK_FALSE(WireEnum<CommentHandler::Kind>::decode(0));
}

TEST_CASE("Syntax options wire presence codes truncations and reserved fields", "[slcu]") {
    auto intern = [](std::string_view) -> nonstd::expected<StringId, std::string> {
        return StringId{1};
    };
    auto resolve = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        return "<api>"sv;
    };
    auto all = captureSyntaxOptions(Bag(LexerOptions{}, PreprocessorOptions{}, ParserOptions{}));
    REQUIRE(all);
    for (uint32_t mask = 0; mask < 8; mask++) {
        auto value = *all;
        if (!(mask & 1))
            value.lexer.reset();
        if (!(mask & 2))
            value.preprocessor.reset();
        if (!(mask & 4))
            value.parser.reset();
        auto bytes = encodeSyntaxOptions(value, intern);
        REQUIRE(bytes);
        CHECK((*bytes)[0] == byte(mask));
        REQUIRE(validateSyntaxOptionsPayload(*bytes));
        auto decoded = decodeSyntaxOptions(*bytes, resolve);
        REQUIRE(decoded);
        CHECK(decoded->lexer.has_value() == bool(mask & 1));
        CHECK(decoded->preprocessor.has_value() == bool(mask & 2));
        CHECK(decoded->parser.has_value() == bool(mask & 4));
        auto again = encodeSyntaxOptions(*decoded, intern);
        REQUIRE(again);
        CHECK(*again == *bytes);
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateSyntaxOptionsPayload(std::span(*bytes).first(size)));
        bytes->push_back(byte{0});
        CHECK_FALSE(validateSyntaxOptionsPayload(*bytes));
    }
    auto value = *all;
    value.preprocessor.reset();
    auto bytes = encodeSyntaxOptions(value, intern);
    REQUIRE(bytes);
    REQUIRE(bytes->size() == 40);
    for (auto offset :
         {size_t(0), size_t(4), size_t(12), size_t(16), size_t(20), size_t(24), size_t(36)}) {
        auto bad = *bytes;
        bad[offset] = byte{255};
        CHECK_FALSE(validateSyntaxOptionsPayload(bad));
    }
    value = *all;
    value.preprocessor->predefines = {"one", "two"};
    bytes = encodeSyntaxOptions(value, intern);
    REQUIRE(bytes);
    CHECK_FALSE(decodeSyntaxOptions(*bytes, resolve, 1));
    CHECK_FALSE(decodeSyntaxOptions(*bytes, resolve, 100, 1));
    CHECK_FALSE(decodeSyntaxOptions(
        *bytes, [](StringId) -> nonstd::expected<std::string_view, std::string> {
            return nonstd::make_unexpected("missing"s);
        }));
}
