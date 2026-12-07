// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ExpressionSnapshot.h"
#include "../../../source/serialization/PatternSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Native pattern snapshots preserve all concrete reference layouts", "[slcu]") {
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
    auto bad = *saved;
    bad.kind = PatternKind::Constant;
    bad.value = PatternSnapshot::Constant{};
    CHECK_FALSE(PatternSnapshotAccess::restore(compilation, bad));
    bad.value = PatternSnapshot::Invalid{};
    CHECK_FALSE(PatternSnapshotAccess::restore(compilation, bad));
    compilation.freeze();
    CHECK_FALSE(PatternSnapshotAccess::restore(compilation, *saved));
}
