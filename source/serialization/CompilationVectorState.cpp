// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationVectorState.h"

#include "RecordIO.h"

#include "slang/numeric/SVInt.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, CompilationVectorPayload* output, uint64_t limit) {
    BinaryReader reader(bytes);
    uint64_t count, previous = 0;
    if (!readCount(reader, count, 16, limit))
        return false;
    for (uint64_t i = 0; i < count; i++) {
        uint64_t key;
        ObjectId id;
        if (!reader.read(key, 4) || !reader.readZeros(4) || !readId(reader, id) ||
            key <= previous || !validateVectorTypeKey(uint32_t(key)))
            return false;
        previous = key;
        if (output)
            output->entries.push_back({uint32_t(key), id});
    }
    return !reader.remaining();
}
} // namespace

bool validateVectorTypeKey(uint32_t key) {
    auto width = key & uint32_t(SVInt::MAX_BITS);
    auto flags = key >> SVInt::BITWIDTH_BITS;
    // Reg implies four-state. The two other flag bits are signed and four-state.
    return width && flags <= 7 && (!(flags & 4) || (flags & 2));
}

bool validateCompilationVectorPayload(std::span<const byte> bytes) {
    return readPayload(bytes, nullptr, UINT64_MAX);
}

nonstd::expected<std::vector<byte>, std::string> encodeCompilationVectors(
    const CompilationVectorPayload& value) {
    std::vector<byte> bytes;
    appendInteger(bytes, value.entries.size(), 8);
    uint32_t previous = 0;
    for (auto& entry : value.entries) {
        if (!validateVectorTypeKey(entry.key) || entry.key <= previous || !entry.type.value)
            return nonstd::make_unexpected("invalid vector cache key, order or identity"s);
        previous = entry.key;
        appendInteger(bytes, entry.key, 4);
        appendInteger(bytes, 0, 4);
        writeId(bytes, entry.type);
    }
    return bytes;
}

nonstd::expected<CompilationVectorPayload, std::string> decodeCompilationVectors(
    std::span<const byte> bytes, uint64_t maxEntries) {
    CompilationVectorPayload result;
    if (!readPayload(bytes, &result, maxEntries))
        return nonstd::make_unexpected("invalid vector cache framing, key, order or limit"s);
    return result;
}

} // namespace slang::serialization::detail
