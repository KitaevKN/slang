// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "LiteralCodec.h"

namespace slang::serialization::detail {

nonstd::expected<LiteralPayload, std::string> captureLiteral(
    const ast::Compilation& compilation, const ast::Expression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxTextBytes) {
    using ast::ExpressionKind;
    auto snapshot = LiteralSnapshotAccess::capture(compilation, expression, maxTextBytes);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(snapshot->common, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    LiteralPayload result;
    result.common = std::move(*common);
    switch (expression.kind) {
        case ExpressionKind::IntegerLiteral: {
            auto& integer = std::get<LiteralSnapshot::Integer>(snapshot->value);
            auto value = internValue(ConstantValue(integer.value));
            if (!value)
                return nonstd::make_unexpected(value.error());
            result.integer = *value;
            result.flags = uint32_t(integer.isDeclaredUnsized);
            break;
        }
        case ExpressionKind::RealLiteral:
            result.realBits = std::bit_cast<uint64_t>(std::get<double>(snapshot->value));
            break;
        case ExpressionKind::TimeLiteral: {
            auto& time = std::get<LiteralSnapshot::Time>(snapshot->value);
            result.realBits = std::bit_cast<uint64_t>(time.value);
            result.timeScale = time.scale;
            break;
        }
        case ExpressionKind::UnbasedUnsizedIntegerLiteral: {
            auto bit = std::get<logic_t>(snapshot->value);
            result.bit = bit.value == logic_t::x.value   ? 2
                         : bit.value == logic_t::z.value ? 3
                                                         : bit.value;
            break;
        }
        case ExpressionKind::NullLiteral:
        case ExpressionKind::UnboundedLiteral:
            break;
        case ExpressionKind::StringLiteral: {
            auto& string = std::get<LiteralSnapshot::String>(snapshot->value);
            auto text = context.string(string.value);
            if (!text)
                return nonstd::make_unexpected(text.error());
            auto raw = context.string(string.rawValue);
            if (!raw)
                return nonstd::make_unexpected(raw.error());
            auto integer = internValue(*string.integer);
            if (!integer)
                return nonstd::make_unexpected(integer.error());
            result.text = *text;
            result.rawText = *raw;
            result.integer = *integer;
            break;
        }
        default:
            return nonstd::make_unexpected("unsupported literal capture kind"s);
    }
    if (!validateLiteralState(result, builtins))
        return nonstd::make_unexpected("invalid captured literal references"s);
    return result;
}

nonstd::expected<LiteralSnapshot, std::string> decodeLiteralSnapshot(
    const LiteralPayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxTextBytes) {
    using ast::ExpressionKind;
    if (!validateLiteralState(value, builtins))
        return nonstd::make_unexpected("invalid literal restore references"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    LiteralSnapshot result;
    result.common = std::move(*common);
    const ConstantValue* integer = nullptr;
    if (value.integer.value) {
        integer = resolveValue(value.integer);
        if (!integer || !integer->isInteger())
            return nonstd::make_unexpected("missing or incorrectly typed literal integer"s);
    }
    switch (result.common.kind) {
        case ExpressionKind::IntegerLiteral:
            result.value = LiteralSnapshot::Integer{integer->integer(), bool(value.flags & 1)};
            break;
        case ExpressionKind::RealLiteral:
            result.value = std::bit_cast<double>(value.realBits);
            break;
        case ExpressionKind::TimeLiteral:
            result.value = LiteralSnapshot::Time{std::bit_cast<double>(value.realBits),
                                                 *value.timeScale};
            break;
        case ExpressionKind::UnbasedUnsizedIntegerLiteral:
            result.value = value.bit == 2   ? logic_t::x
                           : value.bit == 3 ? logic_t::z
                                            : logic_t(uint8_t(value.bit));
            break;
        case ExpressionKind::NullLiteral:
        case ExpressionKind::UnboundedLiteral:
            break;
        case ExpressionKind::StringLiteral: {
            auto text = context.string(value.text);
            if (!text)
                return nonstd::make_unexpected(text.error());
            auto raw = context.string(value.rawText);
            if (!raw)
                return nonstd::make_unexpected(raw.error());
            if (text->size() > maxTextBytes || raw->size() > maxTextBytes - text->size())
                return nonstd::make_unexpected("literal text limit exceeded"s);
            result.value = LiteralSnapshot::String{std::string(*text), std::string(*raw), integer};
            break;
        }
        default:
            return nonstd::make_unexpected("unsupported literal restore kind"s);
    }
    return result;
}

} // namespace slang::serialization::detail
