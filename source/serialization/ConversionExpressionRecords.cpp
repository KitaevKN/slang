// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConversionExpressionRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool valid(const ConversionExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    return WireEnum<ast::ExpressionKind>::decode(value.common.kind) ==
               ast::ExpressionKind::Conversion &&
           validateExpressionState(value.common, builtins) &&
           WireEnum<ast::ConversionKind>::decode(value.conversionKind) &&
           validateReference(value.operand, RecordDomain::Object, false, builtins);
}

bool readPayload(std::span<const byte> bytes, std::span<const byte>& common,
                 ConversionExpressionPayload& value) {
    BinaryReader reader(bytes);
    uint64_t size, kind, op, flags;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(kind, 4) ||
        WireEnum<ast::ExpressionKind>::decode(uint32_t(kind)) != ast::ExpressionKind::Conversion ||
        !reader.read(op, 4) || !reader.read(flags, 4) || flags > 1 ||
        !readReferenceShape(reader, value.operand, RecordDomain::Object, false) ||
        !readId(reader, value.implicitOpStart, true) ||
        !readId(reader, value.implicitOpEnd, true) || reader.remaining())
        return false;
    value.conversionKind = uint32_t(op);
    value.isConstCast = flags != 0;
    return WireEnum<ast::ConversionKind>::decode(value.conversionKind).has_value();
}
} // namespace

bool validateConversionExpressionPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    ConversionExpressionPayload value;
    return readPayload(bytes, common, value);
}

nonstd::expected<std::vector<byte>, std::string> encodeConversionExpressionPayload(
    const ConversionExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid conversion expression state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    appendInteger(bytes, value.conversionKind, 4);
    appendInteger(bytes, value.isConstCast ? 1 : 0, 4);
    auto operand = encodeReference(value.operand, RecordDomain::Object, false, builtins);
    if (!operand)
        return nonstd::make_unexpected(operand.error());
    bytes.insert(bytes.end(), operand->begin(), operand->end());
    writeId(bytes, value.implicitOpStart);
    writeId(bytes, value.implicitOpEnd);
    return bytes;
}

nonstd::expected<ConversionExpressionPayload, std::string> decodeConversionExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    ConversionExpressionPayload result;
    std::span<const byte> common;
    if (!readPayload(bytes, common, result))
        return nonstd::make_unexpected("invalid conversion expression framing"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid conversion expression references"s);
    return result;
}

} // namespace slang::serialization::detail
