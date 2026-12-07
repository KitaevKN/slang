// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PatternSnapshot.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/Expression.h"
#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {

nonstd::expected<PatternSnapshot, std::string> PatternSnapshotAccess::capture(
    const ast::Pattern& pattern, uint64_t maxFields) {
    PatternSnapshot result;
    result.kind = pattern.kind;
    result.syntax = pattern.syntax;
    result.sourceRange = pattern.sourceRange;
    switch (pattern.kind) {
        case ast::PatternKind::Invalid:
            result.value = PatternSnapshot::Invalid{pattern.as<ast::InvalidPattern>().child};
            break;
        case ast::PatternKind::Wildcard:
            result.value = std::monostate{};
            break;
        case ast::PatternKind::Constant: {
            auto& expression = pattern.as<ast::ConstantPattern>().expr;
            if (!expression.getConstant() || expression.getConstant()->bad())
                return nonstd::make_unexpected("constant pattern has no successful cached value"s);
            result.value = PatternSnapshot::Constant{&expression};
            break;
        }
        case ast::PatternKind::Variable:
            result.value = PatternSnapshot::Variable{&pattern.as<ast::VariablePattern>().variable};
            break;
        case ast::PatternKind::Tagged: {
            auto& tagged = pattern.as<ast::TaggedPattern>();
            result.value = PatternSnapshot::Tagged{&tagged.member, tagged.valuePattern};
            break;
        }
        case ast::PatternKind::Structure: {
            auto fields = pattern.as<ast::StructurePattern>().patterns;
            if (fields.size() > maxFields)
                return nonstd::make_unexpected("pattern field count limit exceeded"s);
            result.value = PatternSnapshot::Structure(fields.begin(), fields.end());
            break;
        }
        default:
            return nonstd::make_unexpected("unknown native pattern kind"s);
    }
    return result;
}

nonstd::expected<ast::Pattern*, std::string> PatternSnapshotAccess::restore(
    ast::Compilation& compilation, const PatternSnapshot& snapshot, uint64_t maxFields) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore a pattern into a frozen compilation"s);
    auto ownedSymbol = [&](const ast::Symbol& symbol) {
        auto parent = symbol.getParentScope();
        return !parent || &parent->getCompilation() == &compilation;
    };
    ast::Pattern* result = nullptr;
    switch (snapshot.kind) {
        case ast::PatternKind::Invalid:
            if (auto state = std::get_if<PatternSnapshot::Invalid>(&snapshot.value))
                result = compilation.emplace<ast::InvalidPattern>(state->child);
            break;
        case ast::PatternKind::Wildcard:
            if (std::holds_alternative<std::monostate>(snapshot.value))
                result = compilation.emplace<ast::WildcardPattern>(SourceRange{});
            break;
        case ast::PatternKind::Constant:
            if (auto state = std::get_if<PatternSnapshot::Constant>(&snapshot.value);
                state && state->expression && state->expression->getConstant() &&
                !state->expression->getConstant()->bad())
                result = compilation.emplace<ast::ConstantPattern>(*state->expression,
                                                                   SourceRange{});
            break;
        case ast::PatternKind::Variable:
            if (auto state = std::get_if<PatternSnapshot::Variable>(&snapshot.value);
                state && state->variable && ownedSymbol(*state->variable))
                result = compilation.emplace<ast::VariablePattern>(*state->variable, SourceRange{});
            break;
        case ast::PatternKind::Tagged:
            if (auto state = std::get_if<PatternSnapshot::Tagged>(&snapshot.value);
                state && state->member && ownedSymbol(*state->member))
                result = compilation.emplace<ast::TaggedPattern>(*state->member, state->pattern,
                                                                 SourceRange{});
            break;
        case ast::PatternKind::Structure:
            if (auto state = std::get_if<PatternSnapshot::Structure>(&snapshot.value);
                state && state->size() <= maxFields) {
                for (auto& field : *state)
                    if (!ownedSymbol(*field.field))
                        return nonstd::make_unexpected("foreign structure pattern field"s);
                auto fields = compilation.copyFrom(
                    std::span<const ast::StructurePattern::FieldPattern>(*state));
                result = compilation.emplace<ast::StructurePattern>(fields, SourceRange{});
            }
            break;
        default:
            break;
    }
    if (!result)
        return nonstd::make_unexpected("invalid pattern restore state"s);
    result->syntax = snapshot.syntax;
    result->sourceRange = snapshot.sourceRange;
    return result;
}

} // namespace slang::serialization::detail
