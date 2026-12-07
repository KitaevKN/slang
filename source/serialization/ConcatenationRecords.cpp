// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConcatenationRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

bool validateConcatenationState(const ConcatenationPayload& value,
                                std::span<const BuiltinReference> builtins) {
    auto kind = WireEnum<ast::ExpressionKind>::decode(value.common.kind);
    if (!validateExpressionState(value.common, builtins))
        return false;
    if (kind == ast::ExpressionKind::Concatenation) {
        if (value.count != Reference{})
            return false;
    }
    else if (kind == ast::ExpressionKind::Replication) {
        if (value.operands.size() != 1 ||
            !validateReference(value.count, RecordDomain::Object, false, builtins))
            return false;
    }
    else
        return false;
    for (auto operand : value.operands)
        if (!validateReference(operand, RecordDomain::Object, false, builtins))
            return false;
    return true;
}

namespace {
bool readPayload(std::span<const byte> bytes, ast::ExpressionKind kind,
                 std::span<const byte>& common, ConcatenationPayload* output, uint64_t budget) {
    if (kind != ast::ExpressionKind::Concatenation && kind != ast::ExpressionKind::Replication)
        return false;
    BinaryReader reader(bytes);
    uint64_t size, code, count;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(code, 4) || WireEnum<ast::ExpressionKind>::decode(uint32_t(code)) != kind)
        return false;
    ConcatenationPayload value;
    if (kind == ast::ExpressionKind::Replication) {
        if (!budget || !readReferenceShape(reader, value.count, RecordDomain::Object, false))
            return false;
        count = 1;
    }
    else if (!readCount(reader, count, 16, budget))
        return false;
    for (uint64_t i = 0; i < count; i++) {
        Reference operand;
        if (!readReferenceShape(reader, operand, RecordDomain::Object, false))
            return false;
        if (output)
            value.operands.push_back(operand);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateConcatenationPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readPayload(bytes, ast::ExpressionKind::Concatenation, common, nullptr, UINT64_MAX);
}

bool validateReplicationPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readPayload(bytes, ast::ExpressionKind::Replication, common, nullptr, UINT64_MAX);
}

nonstd::expected<std::vector<byte>, std::string> encodeConcatenationPayload(
    const ConcatenationPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateConcatenationState(value, builtins))
        return nonstd::make_unexpected("invalid concatenation state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    auto append = [&](const Reference& ref) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        if (!encoded)
            return false;
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
        return true;
    };
    if (value.count.tag != ReferenceTag::Null) {
        if (!append(value.count))
            return nonstd::make_unexpected("invalid replication count reference"s);
    }
    else
        appendInteger(bytes, value.operands.size(), 8);
    for (auto operand : value.operands)
        if (!append(operand))
            return nonstd::make_unexpected("invalid concatenation operand reference"s);
    return bytes;
}

nonstd::expected<ConcatenationPayload, std::string> decodeConcatenationPayload(
    std::span<const byte> bytes, ast::ExpressionKind kind,
    std::span<const BuiltinReference> builtins, uint64_t maxOperands, uint64_t maxAttributes) {
    std::span<const byte> common;
    ConcatenationPayload result;
    if (!readPayload(bytes, kind, common, &result, maxOperands))
        return nonstd::make_unexpected("invalid concatenation framing or operand limit"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!validateConcatenationState(result, builtins))
        return nonstd::make_unexpected("invalid concatenation references"s);
    return result;
}

} // namespace slang::serialization::detail
