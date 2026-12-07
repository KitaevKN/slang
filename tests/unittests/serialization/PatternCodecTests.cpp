// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ExpressionSnapshot.h"
#include "../../../source/serialization/PatternCodec.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Pattern codecs preserve identities across binary records and reject wrong targets",
          "[slcu]") {
    auto kind = GENERATE(PatternKind::Invalid, PatternKind::Wildcard, PatternKind::Constant,
                         PatternKind::Variable, PatternKind::Tagged, PatternKind::Structure);
    Compilation compilation;
    auto expression = compilation.emplace<IntegerLiteral>(compilation, compilation.getIntType(),
                                                          SVInt(32, 7, true), false, SourceRange{});
    auto common = ExpressionSnapshotAccess::capture(compilation, *expression);
    REQUIRE(common);
    common->constant = compilation.allocConstant(SVInt(32, 7, true));
    REQUIRE(ExpressionSnapshotAccess::restore(compilation, *expression, *common));
    auto variable = compilation.emplace<PatternVarSymbol>("v", SourceLocation{},
                                                          compilation.getIntType());
    auto field = compilation.emplace<FieldSymbol>("f", SourceLocation{}, 0, 0);
    auto child = compilation.emplace<WildcardPattern>(SourceRange{});
    PatternSnapshot input;
    input.kind = kind;
    input.sourceRange = SourceRange(SourceLocation(BufferID::getPlaceholder(), 3),
                                    SourceLocation(BufferID::getPlaceholder(), 9));
    switch (kind) {
        case PatternKind::Invalid:
            input.value = PatternSnapshot::Invalid{child};
            break;
        case PatternKind::Wildcard:
            input.value = std::monostate{};
            break;
        case PatternKind::Constant:
            input.value = PatternSnapshot::Constant{expression};
            break;
        case PatternKind::Variable:
            input.value = PatternSnapshot::Variable{variable};
            break;
        case PatternKind::Tagged:
            input.value = PatternSnapshot::Tagged{field, child};
            break;
        case PatternKind::Structure:
            input.value = PatternSnapshot::Structure{{field, child}, {field, child}};
            break;
    }
    auto restored = PatternSnapshotAccess::restore(compilation, input);
    REQUIRE(restored);
    CHECK((*restored)->kind == kind);
    CHECK((*restored)->sourceRange == input.sourceRange);
    auto captureString = [](std::string_view) -> nonstd::expected<StringId, std::string> {
        FAIL("unexpected pattern string");
        return StringId{};
    };
    auto captureLocation = [](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
        return loc == SourceLocation{} ? LocationId{} : LocationId{loc.offset() + 1};
    };
    auto captureSyntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
        FAIL("unexpected pattern syntax");
        return SyntaxId{};
    };
    auto captureSymbol = [&](const Symbol& symbol) -> nonstd::expected<Reference, std::string> {
        REQUIRE((&symbol == field || &symbol == variable));
        return localReference(ObjectId{&symbol == field ? 3u : 4u});
    };
    auto captureExpression =
        [&](const Expression& expr) -> nonstd::expected<Reference, std::string> {
        CHECK(&expr == expression);
        return localReference(ObjectId{1});
    };
    auto captureChild = [&](const Pattern& pattern) -> nonstd::expected<Reference, std::string> {
        CHECK(&pattern == child);
        return localReference(ObjectId{2});
    };
    auto payload = capturePattern(**restored,
                                  {captureString, captureLocation, captureSyntax, captureSymbol},
                                  captureExpression, captureChild);
    REQUIRE(payload);
    auto bytes = encodePatternPayload(*payload);
    REQUIRE(bytes);
    auto decoded = decodePatternPayload(*bytes, kind);
    REQUIRE(decoded);
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> { return ""sv; };
    auto location = [](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        if (id.value > 10)
            return nonstd::make_unexpected("missing pattern test location"s);
        return id.value ? SourceLocation(BufferID::getPlaceholder(), id.value - 1)
                        : SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{3}))
            return field;
        return ref == localReference(ObjectId{4}) ? variable : nullptr;
    };
    auto resolveExpression = [&](const Reference& ref) -> const Expression* {
        return ref == localReference(ObjectId{1}) ? expression : nullptr;
    };
    auto resolveChild = [&](const Reference& ref) -> const Pattern* {
        return ref == localReference(ObjectId{2}) ? child : nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto restoredState = decodePatternSnapshot(*decoded, context, resolveExpression, resolveChild);
    REQUIRE(restoredState);
    auto bad = *decoded;
    bad.common.syntax = SyntaxId{999};
    CHECK_FALSE(decodePatternSnapshot(bad, context, resolveExpression, resolveChild));
    bad = *decoded;
    bad.common.start = LocationId{999};
    CHECK_FALSE(decodePatternSnapshot(bad, context, resolveExpression, resolveChild));
    if (kind == PatternKind::Variable || kind == PatternKind::Tagged) {
        bad = *decoded;
        bad.symbol = localReference(ObjectId{kind == PatternKind::Variable ? 3u : 4u});
        CHECK_FALSE(decodePatternSnapshot(bad, context, resolveExpression, resolveChild));
    }
    if (kind == PatternKind::Structure) {
        bad = *decoded;
        bad.fields.front().symbol = localReference(ObjectId{4});
        CHECK_FALSE(decodePatternSnapshot(bad, context, resolveExpression, resolveChild));
        bad = *decoded;
        bad.fields.front().pattern = localReference(ObjectId{1});
        CHECK_FALSE(decodePatternSnapshot(bad, context, resolveExpression, resolveChild));
    }
    bytes->clear();
    bytes->shrink_to_fit();
    restored = PatternSnapshotAccess::restore(compilation, *restoredState);
    REQUIRE(restored);
    auto saved = PatternSnapshotAccess::capture(**restored);
    REQUIRE(saved);
    CHECK(saved->kind == kind);
    CHECK(saved->sourceRange == input.sourceRange);
    switch (kind) {
        case PatternKind::Invalid:
            CHECK(std::get<PatternSnapshot::Invalid>(saved->value).child == child);
            break;
        case PatternKind::Wildcard:
            CHECK(std::holds_alternative<std::monostate>(saved->value));
            break;
        case PatternKind::Constant:
            CHECK(std::get<PatternSnapshot::Constant>(saved->value).expression == expression);
            break;
        case PatternKind::Variable:
            CHECK(std::get<PatternSnapshot::Variable>(saved->value).variable == variable);
            break;
        case PatternKind::Tagged: {
            auto& tagged = std::get<PatternSnapshot::Tagged>(saved->value);
            CHECK(tagged.member == field);
            CHECK(tagged.pattern == child);
            break;
        }
        case PatternKind::Structure: {
            CHECK_FALSE(PatternSnapshotAccess::capture(**restored, 1));
            CHECK_FALSE(PatternSnapshotAccess::restore(compilation, input, 1));
            input.value = std::monostate{};
            saved->value = std::monostate{};
            auto fields = (*restored)->as<StructurePattern>().patterns;
            REQUIRE(fields.size() == 2);
            for (auto& item : fields) {
                CHECK(item.field.get() == field);
                CHECK(item.pattern.get() == child);
            }
            break;
        }
    }
    auto badSnapshot = *saved;
    badSnapshot.kind = PatternKind::Constant;
    badSnapshot.value = PatternSnapshot::Constant{};
    CHECK_FALSE(PatternSnapshotAccess::restore(compilation, badSnapshot));
    badSnapshot.value = PatternSnapshot::Invalid{};
    CHECK_FALSE(PatternSnapshotAccess::restore(compilation, badSnapshot));
    compilation.freeze();
    CHECK_FALSE(PatternSnapshotAccess::restore(compilation, *saved));
}
