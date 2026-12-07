// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "LiteralSnapshot.h"

#include "TimeScaleIO.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/LiteralExpressions.h"

namespace slang::serialization::detail {
namespace {
using namespace ast;
bool valid(const LiteralSnapshot& value, uint64_t maxTextBytes) {
    switch (value.common.kind) {
        case ExpressionKind::IntegerLiteral: {
            auto integer = std::get_if<LiteralSnapshot::Integer>(&value.value);
            return integer && integer->value.getBitWidth() &&
                   integer->value.getBitWidth() <= SVInt::MAX_BITS;
        }
        case ExpressionKind::RealLiteral:
            return std::holds_alternative<double>(value.value);
        case ExpressionKind::TimeLiteral: {
            auto time = std::get_if<LiteralSnapshot::Time>(&value.value);
            return time && validTimeScale(time->scale);
        }
        case ExpressionKind::UnbasedUnsizedIntegerLiteral: {
            auto bit = std::get_if<logic_t>(&value.value);
            return bit && (bit->value <= 1 || bit->isUnknown());
        }
        case ExpressionKind::NullLiteral:
        case ExpressionKind::UnboundedLiteral:
            return std::holds_alternative<std::monostate>(value.value);
        case ExpressionKind::StringLiteral: {
            auto string = std::get_if<LiteralSnapshot::String>(&value.value);
            return string && string->integer && string->integer->isInteger() &&
                   string->value.size() <= maxTextBytes &&
                   string->rawValue.size() <= maxTextBytes - string->value.size();
        }
        default:
            return false;
    }
}
} // namespace

nonstd::expected<LiteralSnapshot, std::string> LiteralSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::Expression& expression, uint64_t maxTextBytes) {
    auto common = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!common)
        return nonstd::make_unexpected(common.error());
    LiteralSnapshot result;
    result.common = std::move(*common);
    switch (expression.kind) {
        case ExpressionKind::IntegerLiteral: {
            auto& integer = expression.as<IntegerLiteral>();
            result.value = LiteralSnapshot::Integer{integer.getValue(), integer.isDeclaredUnsized};
            break;
        }
        case ExpressionKind::RealLiteral:
            result.value = expression.as<RealLiteral>().getValue();
            break;
        case ExpressionKind::TimeLiteral: {
            auto& time = expression.as<TimeLiteral>();
            result.value = LiteralSnapshot::Time{time.getValue(), time.getScale()};
            break;
        }
        case ExpressionKind::UnbasedUnsizedIntegerLiteral:
            result.value = expression.as<UnbasedUnsizedIntegerLiteral>().getLiteralValue();
            break;
        case ExpressionKind::NullLiteral:
        case ExpressionKind::UnboundedLiteral:
            break;
        case ExpressionKind::StringLiteral: {
            auto& string = expression.as<StringLiteral>();
            if (string.getValue().size() > maxTextBytes ||
                string.getRawValue().size() > maxTextBytes - string.getValue().size())
                return nonstd::make_unexpected("literal text limit exceeded"s);
            result.value = LiteralSnapshot::String{std::string(string.getValue()),
                                                   std::string(string.getRawValue()),
                                                   &string.getIntValue()};
            break;
        }
        default:
            return nonstd::make_unexpected("unsupported literal snapshot kind"s);
    }
    if (!valid(result, maxTextBytes))
        return nonstd::make_unexpected("invalid native literal state"s);
    return result;
}

nonstd::expected<ast::Expression*, std::string> LiteralSnapshotAccess::restore(
    ast::Compilation& compilation, const LiteralSnapshot& snapshot, uint64_t maxTextBytes) {
    if (compilation.isFrozen() || !snapshot.common.type || !valid(snapshot, maxTextBytes))
        return nonstd::make_unexpected("invalid literal restore state"s);
    auto& type = *snapshot.common.type;
    Expression* result;
    switch (snapshot.common.kind) {
        case ExpressionKind::IntegerLiteral: {
            auto& integer = std::get<LiteralSnapshot::Integer>(snapshot.value);
            result = compilation.emplace<IntegerLiteral>(compilation, type, integer.value,
                                                         integer.isDeclaredUnsized, SourceRange{});
            break;
        }
        case ExpressionKind::RealLiteral:
            result = compilation.emplace<RealLiteral>(type, std::get<double>(snapshot.value),
                                                      SourceRange{});
            break;
        case ExpressionKind::TimeLiteral: {
            auto& time = std::get<LiteralSnapshot::Time>(snapshot.value);
            result = compilation.emplace<TimeLiteral>(type, time.value, time.scale, SourceRange{});
            break;
        }
        case ExpressionKind::UnbasedUnsizedIntegerLiteral:
            result = compilation.emplace<UnbasedUnsizedIntegerLiteral>(
                type, std::get<logic_t>(snapshot.value), SourceRange{});
            break;
        case ExpressionKind::NullLiteral:
            result = compilation.emplace<NullLiteral>(type, SourceRange{});
            break;
        case ExpressionKind::UnboundedLiteral:
            result = compilation.emplace<UnboundedLiteral>(type, SourceRange{});
            break;
        case ExpressionKind::StringLiteral: {
            auto& string = std::get<LiteralSnapshot::String>(snapshot.value);
            auto copy = [&](const std::string& text) {
                auto storage = compilation.copyFrom(
                    std::span<const char>(text.data(), text.size()));
                return std::string_view(storage.data(), storage.size());
            };
            result = compilation.emplace<StringLiteral>(type, copy(string.value),
                                                        copy(string.rawValue), *string.integer,
                                                        SourceRange{});
            break;
        }
        default:
            SLANG_UNREACHABLE;
    }
    auto restored = ExpressionSnapshotAccess::restore(compilation, *result, snapshot.common);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    return result;
}

} // namespace slang::serialization::detail
