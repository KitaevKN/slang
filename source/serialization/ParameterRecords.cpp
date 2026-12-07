// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ParameterRecords.h"

#include "RecordIO.h"
#include <algorithm>

namespace slang::serialization::detail {
namespace {
bool validState(const ParameterPayload& value) {
    bool hasType = value.type.tag != ReferenceTag::Null;
    bool hasInitializer = value.initializer.tag != ReferenceTag::Null;
    bool mayOmit = value.isPort && !value.isLocal;
    switch (value.kind) {
        case ParameterPayload::Kind::SyntaxValue:
        case ParameterPayload::Kind::SyntaxType:
            return value.syntax.value && value.declaration.value && !hasType && !hasInitializer;
        case ParameterPayload::Kind::GivenValue:
            return !value.syntax.value && !value.declaration.value && hasType &&
                   (hasInitializer || mayOmit);
        case ParameterPayload::Kind::GivenType:
            return !value.syntax.value && !value.declaration.value && !hasInitializer &&
                   (hasType || mayOmit);
    }
    return false;
}

bool readPayload(std::span<const byte> bytes, ParameterPayload& value, bool populate,
                 uint64_t maxAttributes) {
    BinaryReader reader(bytes);
    uint64_t kind, count;
    if (!reader.read(kind, 1) || kind < 1 || kind > 4 || !readBool(reader, value.isLocal) ||
        !readBool(reader, value.isPort) || !reader.readZeros(5) || !readId(reader, value.name) ||
        !readId(reader, value.location, true) || !readId(reader, value.syntax, true) ||
        !readId(reader, value.declaration, true) ||
        !readReferenceShape(reader, value.type, RecordDomain::Object, true) ||
        !readReferenceShape(reader, value.initializer, RecordDomain::Object, true) ||
        value.initializer.tag == ReferenceTag::Builtin ||
        !readCount(reader, count, 8, maxAttributes) || count != reader.remaining() / 8)
        return false;
    value.kind = ParameterPayload::Kind(kind);
    if (!validState(value))
        return false;
    if (populate)
        value.attributes.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        SyntaxId attribute;
        if (!readId(reader, attribute))
            return false;
        if (populate)
            value.attributes.push_back(attribute);
    }
    return !reader.remaining();
}
} // namespace

bool validateParameterPayload(std::span<const byte> bytes) {
    ParameterPayload value;
    return readPayload(bytes, value, false, UINT64_MAX);
}

bool validateParameterState(const ParameterPayload& value,
                            std::span<const BuiltinReference> builtins) {
    if (!value.name.value || !validState(value) ||
        !validateReference(value.type, RecordDomain::Object, true, builtins) ||
        !validateReference(value.initializer, RecordDomain::Object, true, builtins) ||
        value.initializer.tag == ReferenceTag::Builtin)
        return false;
    return std::ranges::all_of(value.attributes, [](auto id) { return id.value != 0; });
}

nonstd::expected<std::vector<byte>, std::string> encodeParameterPayload(
    const ParameterPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateParameterState(value, builtins))
        return nonstd::make_unexpected("invalid parameter declaration state"s);
    std::vector<byte> bytes;
    appendInteger(bytes, uint8_t(value.kind), 1);
    appendInteger(bytes, value.isLocal, 1);
    appendInteger(bytes, value.isPort, 1);
    bytes.insert(bytes.end(), 5, byte{0});
    writeId(bytes, value.name);
    writeId(bytes, value.location);
    writeId(bytes, value.syntax);
    writeId(bytes, value.declaration);
    for (auto ref : {value.type, value.initializer}) {
        auto encoded = encodeReference(ref, RecordDomain::Object, true, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    appendInteger(bytes, value.attributes.size(), 8);
    for (auto attribute : value.attributes)
        writeId(bytes, attribute);
    return bytes;
}

nonstd::expected<ParameterPayload, std::string> decodeParameterPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    ParameterPayload result;
    if (!readPayload(bytes, result, true, maxAttributes) ||
        !validateParameterState(result, builtins))
        return nonstd::make_unexpected("invalid parameter declaration payload or limit"s);
    return result;
}

} // namespace slang::serialization::detail
