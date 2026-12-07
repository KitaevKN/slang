// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SlcuWireEnums.h"
#include "Test.h"
#include <set>

using namespace slang::serialization::detail;

namespace {
template<typename T, typename Range>
void checkEnum(const Range& values) {
    std::set<uint32_t> codes;
    for (T value : values) {
        auto code = WireEnum<T>::encode(value);
        REQUIRE(code);
        CHECK(*code != 0);
        CHECK(codes.insert(*code).second);
        CHECK(WireEnum<T>::decode(*code) == value);
    }
    CHECK_FALSE(WireEnum<T>::decode(0));
    CHECK_FALSE(WireEnum<T>::decode(UINT32_MAX));
}
} // namespace

TEST_CASE("SLCU explicit wire enums cover every current runtime value", "[slcu]") {
    checkEnum<parsing::TokenKind>(parsing::TokenKind_traits::values);
    checkEnum<parsing::TriviaKind>(parsing::TriviaKind_traits::values);
    checkEnum<parsing::KnownSystemName>(parsing::KnownSystemName_traits::values);
    checkEnum<syntax::SyntaxKind>(syntax::SyntaxKind_traits::values);
    checkEnum<LiteralBase>(LiteralBase_traits::values);
    checkEnum<TimeUnit>(TimeUnit_traits::values);
    checkEnum<ast::SymbolKind>(ast::SymbolKind_traits::values);
    checkEnum<LanguageVersion>(std::array{LanguageVersion::v1364_2005, LanguageVersion::v1800_2017,
                                          LanguageVersion::v1800_2023});
    checkEnum<parsing::KeywordVersion>(std::array{
        parsing::KeywordVersion::v1364_1995, parsing::KeywordVersion::v1364_2001_noconfig,
        parsing::KeywordVersion::v1364_2001, parsing::KeywordVersion::v1364_2005,
        parsing::KeywordVersion::v1800_2005, parsing::KeywordVersion::v1800_2009,
        parsing::KeywordVersion::v1800_2012, parsing::KeywordVersion::v1800_2017,
        parsing::KeywordVersion::v1800_2023});
    checkEnum<parsing::CommentHandler::Kind>(
        std::array{parsing::CommentHandler::Protect, parsing::CommentHandler::TranslateOff,
                   parsing::CommentHandler::LintOn, parsing::CommentHandler::LintOff,
                   parsing::CommentHandler::LintSave, parsing::CommentHandler::LintRestore,
                   parsing::CommentHandler::LintWaive});
    CHECK_FALSE(WireEnum<parsing::TokenKind>::encode(parsing::TokenKind(UINT16_MAX)));
    CHECK_FALSE(WireEnum<parsing::TriviaKind>::encode(parsing::TriviaKind(UINT8_MAX)));
    // Fixture codes are schema values, independent of the runtime enum ordering.
    CHECK(WireEnum<LiteralBase>::encode(LiteralBase::Binary) == 1);
    CHECK(WireEnum<LiteralBase>::decode(4) == LiteralBase::Hex);
    CHECK(WireEnum<TimeUnit>::encode(TimeUnit::Femtoseconds) == 6);
}
