// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SymbolRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
bool validateAttributeReference(const Reference& ref) {
    return (ref.tag == ReferenceTag::Local || ref.tag == ReferenceTag::External) &&
           validateReference(ref, RecordDomain::Object, false, {});
}

namespace {
bool validKind(uint32_t code) {
    auto kind = WireEnum<ast::SymbolKind>::decode(code);
    return kind && *kind != ast::SymbolKind::Unknown;
}

bool readPayload(std::span<const byte> bytes, SymbolPayload* output, uint64_t budget) {
    BinaryReader reader(bytes);
    uint64_t kind, count;
    SymbolPayload value;
    if (!reader.read(kind, 4) || !validKind(uint32_t(kind)) || !reader.readZeros(4) ||
        !readId(reader, value.name) || !readId(reader, value.location, true) ||
        !readId(reader, value.syntax, true) || !readCount(reader, count, 16, budget))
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

bool validateSymbolPayload(std::span<const byte> payload) {
    return readPayload(payload, nullptr, UINT64_MAX);
}

bool validateSymbolState(const SymbolPayload& value) {
    if (!validKind(value.kind) || !value.name.value)
        return false;
    for (auto& ref : value.attributes)
        if (!validateAttributeReference(ref))
            return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeSymbolPayload(const SymbolPayload& value) {
    if (!validateSymbolState(value))
        return nonstd::make_unexpected("invalid common symbol kind or name"s);
    std::vector<byte> bytes;
    appendInteger(bytes, value.kind, 4);
    appendInteger(bytes, 0, 4);
    writeId(bytes, value.name);
    writeId(bytes, value.location);
    writeId(bytes, value.syntax);
    appendInteger(bytes, value.attributes.size(), 8);
    for (auto& ref : value.attributes) {
        if (!validateAttributeReference(ref))
            return nonstd::make_unexpected("invalid symbol attribute reference"s);
        auto encoded = encodeReference(ref, RecordDomain::Object, false, {});
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    return bytes;
}

nonstd::expected<SymbolPayload, std::string> decodeSymbolPayload(std::span<const byte> bytes,
                                                                 uint64_t maxAttributes) {
    SymbolPayload value;
    if (!readPayload(bytes, nullptr, maxAttributes) || !readPayload(bytes, &value, maxAttributes))
        return nonstd::make_unexpected("invalid common symbol payload or attribute limit"s);
    return value;
}

} // namespace slang::serialization::detail
