// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DimensionRecords.h"

#include "RecordIO.h"

namespace slang::serialization::detail {
namespace {
bool validState(DimensionPayload::Storage storage, uint32_t field, SyntaxId owner, uint64_t count) {
    switch (storage) {
        case DimensionPayload::Storage::SyntaxField:
            return owner.value && !count;
        case DimensionPayload::Storage::Owned:
            return !owner.value && !field;
        default:
            return false;
    }
}

bool readPayload(std::span<const byte> bytes, DimensionPayload* output, uint64_t budget) {
    BinaryReader reader(bytes);
    uint64_t storage, field, count;
    DimensionPayload value;
    if (!reader.read(storage, 1) || !reader.readZeros(3) || !reader.read(field, 4) ||
        !readId(reader, value.owner, true) || !readCount(reader, count, 8, budget))
        return false;
    value.storage = DimensionPayload::Storage(storage);
    value.field = uint32_t(field);
    if (!validState(value.storage, value.field, value.owner, count))
        return false;
    if (output)
        value.elements.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        SyntaxId id;
        if (!readId(reader, id))
            return false;
        if (output)
            value.elements.push_back(id);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateDimensionPayload(std::span<const byte> payload) {
    return readPayload(payload, nullptr, UINT64_MAX);
}

nonstd::expected<std::vector<byte>, std::string> encodeDimensionPayload(
    const DimensionPayload& value) {
    if (!validState(value.storage, value.field, value.owner, value.elements.size()))
        return nonstd::make_unexpected("invalid dimension container state"s);
    std::vector<byte> bytes;
    appendInteger(bytes, uint8_t(value.storage), 1);
    appendInteger(bytes, 0, 3);
    appendInteger(bytes, value.field, 4);
    writeId(bytes, value.owner);
    appendInteger(bytes, value.elements.size(), 8);
    for (auto id : value.elements) {
        if (!id.value)
            return nonstd::make_unexpected("missing dimension syntax identity"s);
        writeId(bytes, id);
    }
    return bytes;
}

nonstd::expected<DimensionPayload, std::string> decodeDimensionPayload(std::span<const byte> bytes,
                                                                       uint64_t maxElements) {
    DimensionPayload value;
    if (!readPayload(bytes, nullptr, maxElements) || !readPayload(bytes, &value, maxElements))
        return nonstd::make_unexpected("invalid dimension payload or element limit"s);
    return value;
}

} // namespace slang::serialization::detail
