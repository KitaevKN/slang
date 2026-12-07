// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationTypeState.h"

#include "RecordIO.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, CompilationTypeState& value) {
    BinaryReader reader(bytes);
    uint64_t enums, structs, unions;
    if (!reader.read(enums, 4) || !reader.read(structs, 4) || !reader.read(unions, 4) ||
        !reader.readZeros(4) || reader.remaining())
        return false;
    value = {uint32_t(enums), uint32_t(structs), uint32_t(unions)};
    return validateCompilationTypeState(value);
}
} // namespace

bool validateCompilationTypeState(const CompilationTypeState& value, uint32_t maxNominalIds) {
    for (auto next : {value.nextEnumId, value.nextStructId, value.nextUnionId})
        if (!next || next > uint32_t(INT_MAX) || next - 1 > maxNominalIds)
            return false;
    return true;
}

bool validateNominalTypeIds(uint32_t nextId, std::span<const uint32_t> ids) {
    if (!nextId || nextId > uint32_t(INT_MAX))
        return false;
    flat_hash_set<uint32_t> seen;
    for (auto id : ids)
        if (!id || id >= nextId || !seen.emplace(id).second)
            return false;
    return true;
}

bool validateCompilationTypePayload(std::span<const byte> bytes) {
    CompilationTypeState value;
    return readPayload(bytes, value);
}

nonstd::expected<std::vector<byte>, std::string> encodeCompilationTypes(
    const CompilationTypeState& value) {
    if (!validateCompilationTypeState(value))
        return nonstd::make_unexpected("invalid compilation nominal type counters"s);
    std::vector<byte> bytes;
    for (auto field : {value.nextEnumId, value.nextStructId, value.nextUnionId, 0u})
        appendInteger(bytes, field, 4);
    return bytes;
}

nonstd::expected<CompilationTypeState, std::string> decodeCompilationTypes(
    std::span<const byte> bytes) {
    CompilationTypeState value;
    if (!readPayload(bytes, value))
        return nonstd::make_unexpected("invalid compilation nominal type payload"s);
    return value;
}

} // namespace slang::serialization::detail
