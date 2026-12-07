// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConditionalExpressionRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
bool validateConditionalExpressionState(const ConditionalExpressionPayload& value,
                                        std::span<const BuiltinReference> builtins) {
    if (WireEnum<ast::ExpressionKind>::decode(value.common.kind) !=
            ast::ExpressionKind::ConditionalOp ||
        !validateExpressionState(value.common, builtins) ||
        !validateReference(value.left, RecordDomain::Object, false, builtins) ||
        !validateReference(value.right, RecordDomain::Object, false, builtins))
        return false;
    for (auto& condition : value.conditions) {
        if (!validateReference(condition.expression, RecordDomain::Object, false, builtins) ||
            !validateReference(condition.pattern, RecordDomain::Object, true, builtins) ||
            (value.isConst && condition.pattern.tag != ReferenceTag::Null))
            return false;
    }
    return true;
}

namespace {
bool readPayload(std::span<const byte> bytes, std::span<const byte>& common,
                 ConditionalExpressionPayload* output, uint64_t budget) {
    BinaryReader reader(bytes);
    ConditionalExpressionPayload value;
    uint64_t size, kind, flags, count;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(kind, 4) ||
        WireEnum<ast::ExpressionKind>::decode(uint32_t(kind)) !=
            ast::ExpressionKind::ConditionalOp ||
        !readReferenceShape(reader, value.left, RecordDomain::Object, false) ||
        !readReferenceShape(reader, value.right, RecordDomain::Object, false) ||
        !readId(reader, value.opLocation, true) || !reader.read(flags, 4) || flags > 3 ||
        !reader.readZeros(4) || !readCount(reader, count, 32, budget))
        return false;
    value.isConst = (flags & 1) != 0;
    value.isTrue = (flags & 2) != 0;
    for (uint64_t i = 0; i < count; i++) {
        ConditionalExpressionPayload::Condition condition;
        if (!readReferenceShape(reader, condition.expression, RecordDomain::Object, false) ||
            !readReferenceShape(reader, condition.pattern, RecordDomain::Object, true) ||
            (value.isConst && condition.pattern.tag != ReferenceTag::Null))
            return false;
        if (output)
            value.conditions.push_back(condition);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateConditionalExpressionPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readPayload(bytes, common, nullptr, UINT64_MAX);
}

nonstd::expected<std::vector<byte>, std::string> encodeConditionalExpressionPayload(
    const ConditionalExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateConditionalExpressionState(value, builtins))
        return nonstd::make_unexpected("invalid conditional expression state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    auto writeReference = [&](const Reference& ref, bool nullable) {
        auto encoded = encodeReference(ref, RecordDomain::Object, nullable, builtins);
        if (!encoded)
            return false;
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
        return true;
    };
    if (!writeReference(value.left, false) || !writeReference(value.right, false))
        return nonstd::make_unexpected("invalid conditional branch reference"s);
    writeId(bytes, value.opLocation);
    appendInteger(bytes, uint32_t(value.isConst) | (uint32_t(value.isTrue) << 1), 4);
    appendInteger(bytes, 0, 4);
    appendInteger(bytes, value.conditions.size(), 8);
    for (auto& condition : value.conditions) {
        if (!writeReference(condition.expression, false) ||
            !writeReference(condition.pattern, true))
            return nonstd::make_unexpected("invalid conditional predicate reference"s);
    }
    return bytes;
}

nonstd::expected<ConditionalExpressionPayload, std::string> decodeConditionalExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxAttributes,
    uint64_t maxConditions) {
    ConditionalExpressionPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, common, &value, maxConditions))
        return nonstd::make_unexpected("invalid conditional expression framing or count"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    value.common = std::move(*expression);
    if (!validateConditionalExpressionState(value, builtins))
        return nonstd::make_unexpected("invalid conditional expression references"s);
    return value;
}

} // namespace slang::serialization::detail
