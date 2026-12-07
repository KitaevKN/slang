// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ExpressionRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, ExpressionPayload* output, uint64_t budget) {
    BinaryReader reader(bytes);
    uint64_t kind, count;
    ExpressionPayload value;
    if (!reader.read(kind, 4) || !WireEnum<ast::ExpressionKind>::decode(uint32_t(kind)) ||
        !reader.readZeros(4) ||
        !readReferenceShape(reader, value.type, RecordDomain::Object, false) ||
        !readId(reader, value.syntax, true) || !readId(reader, value.start, true) ||
        !readId(reader, value.end, true) || !readId(reader, value.constant, true) ||
        !readCount(reader, count, 16, budget))
        return false;
    value.kind = uint32_t(kind);
    if (output)
        value.attributes.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        Reference ref;
        if (!readReferenceShape(reader, ref, RecordDomain::Object, false) ||
            !validateAttributeReference(ref))
            return false;
        if (output)
            value.attributes.push_back(ref);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateExpressionPayload(std::span<const byte> bytes) {
    return readPayload(bytes, nullptr, UINT64_MAX);
}

bool validateExpressionState(const ExpressionPayload& value,
                             std::span<const BuiltinReference> builtins) {
    if (!WireEnum<ast::ExpressionKind>::decode(value.kind) ||
        !validateReference(value.type, RecordDomain::Object, false, builtins))
        return false;
    for (auto ref : value.attributes)
        if (!validateAttributeReference(ref))
            return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeExpressionPayload(
    const ExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateExpressionState(value, builtins))
        return nonstd::make_unexpected("invalid common expression kind or references"s);
    std::vector<byte> bytes;
    appendInteger(bytes, value.kind, 4);
    appendInteger(bytes, 0, 4);
    auto type = encodeReference(value.type, RecordDomain::Object, false, builtins);
    bytes.insert(bytes.end(), type->begin(), type->end());
    writeId(bytes, value.syntax);
    writeId(bytes, value.start);
    writeId(bytes, value.end);
    writeId(bytes, value.constant);
    appendInteger(bytes, value.attributes.size(), 8);
    for (auto ref : value.attributes) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    return bytes;
}

nonstd::expected<ExpressionPayload, std::string> decodeExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    ExpressionPayload value;
    if (!readPayload(bytes, nullptr, maxAttributes) || !readPayload(bytes, &value, maxAttributes) ||
        !validateExpressionState(value, builtins))
        return nonstd::make_unexpected("invalid common expression payload or attribute limit"s);
    return value;
}

} // namespace slang::serialization::detail
