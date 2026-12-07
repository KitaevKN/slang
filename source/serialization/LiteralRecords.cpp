// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "LiteralRecords.h"

#include "RecordIO.h"
#include "TimeScaleIO.h"

namespace slang::serialization::detail {
namespace {
using ast::ExpressionKind;
constexpr std::pair<ExpressionKind, RecordKind> literalKinds[] = {
    {ExpressionKind::IntegerLiteral, RecordKind::IntegerLiteral},
    {ExpressionKind::RealLiteral, RecordKind::RealLiteral},
    {ExpressionKind::TimeLiteral, RecordKind::TimeLiteral},
    {ExpressionKind::UnbasedUnsizedIntegerLiteral, RecordKind::UnbasedLiteral},
    {ExpressionKind::NullLiteral, RecordKind::NullLiteral},
    {ExpressionKind::UnboundedLiteral, RecordKind::UnboundedLiteral},
    {ExpressionKind::StringLiteral, RecordKind::StringLiteral},
};
bool valid(const LiteralPayload& value, ExpressionKind kind) {
    bool integer = kind == ExpressionKind::IntegerLiteral;
    bool string = kind == ExpressionKind::StringLiteral;
    bool real = kind == ExpressionKind::RealLiteral || kind == ExpressionKind::TimeLiteral;
    if ((!integer && !string && value.integer.value) || (!integer && value.flags) ||
        (!real && value.realBits) ||
        (kind != ExpressionKind::TimeLiteral && value.timeScale.has_value()) ||
        (kind != ExpressionKind::UnbasedUnsizedIntegerLiteral && value.bit) ||
        (!string && (value.text.value || value.rawText.value)))
        return false;
    switch (kind) {
        case ExpressionKind::IntegerLiteral:
            return value.integer.value && value.flags < 2;
        case ExpressionKind::RealLiteral:
        case ExpressionKind::NullLiteral:
        case ExpressionKind::UnboundedLiteral:
            return true;
        case ExpressionKind::TimeLiteral:
            return value.timeScale.has_value() && validTimeScale(value.timeScale);
        case ExpressionKind::UnbasedUnsizedIntegerLiteral:
            return value.bit < 4;
        case ExpressionKind::StringLiteral:
            return value.integer.value && value.text.value && value.rawText.value;
        default:
            return false;
    }
}

bool readPayload(std::span<const byte> bytes, ExpressionKind kind, LiteralPayload& value,
                 std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, code;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(code, 4) || WireEnum<ExpressionKind>::decode(uint32_t(code)) != kind)
        return false;
    switch (kind) {
        case ExpressionKind::IntegerLiteral: {
            uint64_t flags;
            if (!readId(reader, value.integer) || !reader.read(flags, 4) || !reader.readZeros(4))
                return false;
            value.flags = uint32_t(flags);
            break;
        }
        case ExpressionKind::RealLiteral:
            if (!reader.read(value.realBits, 8))
                return false;
            break;
        case ExpressionKind::TimeLiteral: {
            TimeScale scale;
            if (!reader.read(value.realBits, 8) || !readTimeValue(reader, scale.base, true) ||
                !readTimeValue(reader, scale.precision, true))
                return false;
            value.timeScale = scale;
            break;
        }
        case ExpressionKind::UnbasedUnsizedIntegerLiteral: {
            uint64_t bit;
            if (!reader.read(bit, 4) || !reader.readZeros(4))
                return false;
            value.bit = uint32_t(bit);
            break;
        }
        case ExpressionKind::NullLiteral:
        case ExpressionKind::UnboundedLiteral:
            break;
        case ExpressionKind::StringLiteral:
            if (!readId(reader, value.text) || !readId(reader, value.rawText) ||
                !readId(reader, value.integer))
                return false;
            break;
        default:
            return false;
    }
    return !reader.remaining() && valid(value, kind);
}

bool validatePayload(std::span<const byte> bytes, ExpressionKind kind) {
    LiteralPayload value;
    std::span<const byte> common;
    return readPayload(bytes, kind, value, common);
}
} // namespace

std::optional<RecordKind> getLiteralRecordKind(ast::ExpressionKind kind) {
    for (auto [expression, record] : literalKinds) {
        if (expression == kind)
            return record;
    }
    return std::nullopt;
}

std::optional<ast::ExpressionKind> getLiteralExpressionKind(RecordKind kind) {
    for (auto [expression, record] : literalKinds) {
        if (record == kind)
            return expression;
    }
    return std::nullopt;
}

bool validateIntegerLiteralPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, ExpressionKind::IntegerLiteral);
}
bool validateRealLiteralPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, ExpressionKind::RealLiteral);
}
bool validateTimeLiteralPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, ExpressionKind::TimeLiteral);
}
bool validateUnbasedLiteralPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, ExpressionKind::UnbasedUnsizedIntegerLiteral);
}
bool validateNullLiteralPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, ExpressionKind::NullLiteral);
}
bool validateUnboundedLiteralPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, ExpressionKind::UnboundedLiteral);
}
bool validateStringLiteralPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, ExpressionKind::StringLiteral);
}

bool validateLiteralState(const LiteralPayload& value, std::span<const BuiltinReference> builtins) {
    auto kind = WireEnum<ExpressionKind>::decode(value.common.kind);
    return kind && validateExpressionState(value.common, builtins) && valid(value, *kind);
}

nonstd::expected<std::vector<byte>, std::string> encodeLiteralPayload(
    const LiteralPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateLiteralState(value, builtins))
        return nonstd::make_unexpected("invalid literal payload state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    switch (*WireEnum<ExpressionKind>::decode(value.common.kind)) {
        case ExpressionKind::IntegerLiteral:
            writeId(bytes, value.integer);
            appendInteger(bytes, value.flags, 4);
            appendInteger(bytes, 0, 4);
            break;
        case ExpressionKind::RealLiteral:
            appendInteger(bytes, value.realBits, 8);
            break;
        case ExpressionKind::TimeLiteral:
            appendInteger(bytes, value.realBits, 8);
            writeTimeScale(bytes, value.timeScale);
            break;
        case ExpressionKind::UnbasedUnsizedIntegerLiteral:
            appendInteger(bytes, value.bit, 4);
            appendInteger(bytes, 0, 4);
            break;
        case ExpressionKind::NullLiteral:
        case ExpressionKind::UnboundedLiteral:
            break;
        case ExpressionKind::StringLiteral:
            writeId(bytes, value.text);
            writeId(bytes, value.rawText);
            writeId(bytes, value.integer);
            break;
        default:
            SLANG_UNREACHABLE;
    }
    return bytes;
}

nonstd::expected<LiteralPayload, std::string> decodeLiteralPayload(
    std::span<const byte> bytes, ExpressionKind kind, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    LiteralPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, kind, value, common))
        return nonstd::make_unexpected("invalid literal payload framing or state"s);
    auto decoded = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!decoded)
        return nonstd::make_unexpected(decoded.error());
    value.common = std::move(*decoded);
    return value;
}

} // namespace slang::serialization::detail
