// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "StatementBlockRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, StatementBlockPayload* output,
                 std::span<const byte>& common, uint64_t budget) {
    BinaryReader reader(bytes);
    StatementBlockPayload value;
    uint64_t size, kind, blockKind, lifetime, count;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::StatementBlock ||
        !reader.read(blockKind, 4) ||
        !WireEnum<ast::StatementBlockKind>::decode(uint32_t(blockKind)) ||
        !reader.read(lifetime, 4) || !WireEnum<ast::VariableLifetime>::decode(uint32_t(lifetime)) ||
        !readReferenceShape(reader, value.statement, RecordDomain::Object, true) ||
        value.statement.tag == ReferenceTag::Builtin || !readCount(reader, count, 16, budget))
        return false;
    value.blockKind = uint32_t(blockKind);
    value.lifetime = uint32_t(lifetime);
    for (uint64_t i = 0; i < count; i++) {
        Reference ref;
        if (!readReferenceShape(reader, ref, RecordDomain::Object, false))
            return false;
        if (output)
            value.blocks.push_back(ref);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateStatementBlockPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readPayload(bytes, nullptr, common, UINT64_MAX);
}

bool validateStatementBlockState(const StatementBlockPayload& value,
                                 std::span<const BuiltinReference> builtins) {
    if (!validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::StatementBlock ||
        !WireEnum<ast::StatementBlockKind>::decode(value.blockKind) ||
        !WireEnum<ast::VariableLifetime>::decode(value.lifetime) ||
        !validateReference(value.statement, RecordDomain::Object, true, builtins) ||
        value.statement.tag == ReferenceTag::Builtin)
        return false;
    for (auto ref : value.blocks)
        if (!validateReference(ref, RecordDomain::Object, false, builtins))
            return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeStatementBlockPayload(
    const StatementBlockPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateStatementBlockState(value, builtins))
        return nonstd::make_unexpected("invalid statement block state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    appendInteger(bytes, value.blockKind, 4);
    appendInteger(bytes, value.lifetime, 4);
    auto statement = encodeReference(value.statement, RecordDomain::Object, true, builtins);
    bytes.insert(bytes.end(), statement->begin(), statement->end());
    appendInteger(bytes, value.blocks.size(), 8);
    for (auto ref : value.blocks) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    return bytes;
}

nonstd::expected<StatementBlockPayload, std::string> decodeStatementBlockPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    StatementBlockPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, &value, common, maxEntries))
        return nonstd::make_unexpected("invalid statement block payload or list limit"s);
    auto symbol = decodeSymbolPayload(common, maxEntries - value.blocks.size());
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateStatementBlockState(value, builtins))
        return nonstd::make_unexpected("invalid statement block references"s);
    return value;
}

} // namespace slang::serialization::detail
