// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "EnumRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {
namespace {
bool readValue(std::span<const byte> bytes, EnumValuePayload* output, std::span<const byte>& common,
               uint64_t budget) {
    BinaryReader reader(bytes);
    EnumValuePayload value;
    uint64_t size, kind, count;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::EnumValue ||
        !readId(reader, value.declaredType) ||
        !readReferenceShape(reader, value.declaration, RecordDomain::Object, true) ||
        value.declaration.tag == ReferenceTag::Builtin || !readId(reader, value.value, true) ||
        !readCount(reader, count, 16, budget))
        return false;
    for (uint64_t i = 0; i < count; i++) {
        Reference ref;
        if (!readReferenceShape(reader, ref, RecordDomain::Object, false))
            return false;
        if (output)
            value.portBackrefs.push_back(ref);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}

bool readDeclaration(std::span<const byte> bytes, EnumDeclarationPayload* output, uint64_t budget) {
    BinaryReader reader(bytes);
    EnumDeclarationPayload value;
    uint64_t count;
    if (!readId(reader, value.syntax) ||
        !readReferenceShape(reader, value.scope, RecordDomain::Object, false) ||
        !readId(reader, value.sharedType, true) || !readCount(reader, count, 8, budget) ||
        ((count == 0) != (value.sharedType.value == 0)))
        return false;
    for (uint64_t i = 0; i < count; i++) {
        ObjectId id;
        if (!readId(reader, id))
            return false;
        if (output)
            value.values.push_back(id);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateEnumValuePayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readValue(bytes, nullptr, common, UINT64_MAX);
}

bool validateEnumValueState(const EnumValuePayload& value,
                            std::span<const BuiltinReference> builtins) {
    if (!validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::EnumValue ||
        !value.declaredType.value || value.declaration.tag == ReferenceTag::Builtin ||
        !validateReference(value.declaration, RecordDomain::Object, true, builtins))
        return false;
    for (auto& ref : value.portBackrefs) {
        if (!validateReference(ref, RecordDomain::Object, false, builtins))
            return false;
    }
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeEnumValuePayload(
    const EnumValuePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateEnumValueState(value, builtins))
        return nonstd::make_unexpected("invalid enum value payload state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.declaredType);
    auto declaration = encodeReference(value.declaration, RecordDomain::Object, true, builtins);
    bytes.insert(bytes.end(), declaration->begin(), declaration->end());
    writeId(bytes, value.value);
    appendInteger(bytes, value.portBackrefs.size(), 8);
    for (auto& ref : value.portBackrefs) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    return bytes;
}

nonstd::expected<EnumValuePayload, std::string> decodeEnumValuePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    EnumValuePayload value;
    std::span<const byte> common;
    if (!readValue(bytes, &value, common, maxEntries))
        return nonstd::make_unexpected("invalid enum value framing or port limit"s);
    auto symbol = decodeSymbolPayload(common, maxEntries - value.portBackrefs.size());
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateEnumValueState(value, builtins))
        return nonstd::make_unexpected("invalid enum value references"s);
    return value;
}

bool validateEnumDeclarationPayload(std::span<const byte> bytes) {
    return readDeclaration(bytes, nullptr, UINT64_MAX);
}

bool validateEnumDeclarationState(const EnumDeclarationPayload& value,
                                  std::span<const BuiltinReference> builtins) {
    if (!value.syntax.value ||
        !validateReference(value.scope, RecordDomain::Object, false, builtins) ||
        (value.values.empty() != (value.sharedType.value == 0)))
        return false;
    flat_hash_set<uint64_t> ids;
    for (auto id : value.values) {
        if (!id.value || id == value.sharedType || !ids.emplace(id.value).second)
            return false;
    }
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeEnumDeclarationPayload(
    const EnumDeclarationPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateEnumDeclarationState(value, builtins))
        return nonstd::make_unexpected("invalid enum declaration payload state"s);
    std::vector<byte> bytes;
    writeId(bytes, value.syntax);
    auto scope = encodeReference(value.scope, RecordDomain::Object, false, builtins);
    bytes.insert(bytes.end(), scope->begin(), scope->end());
    writeId(bytes, value.sharedType);
    appendInteger(bytes, value.values.size(), 8);
    for (auto id : value.values)
        writeId(bytes, id);
    return bytes;
}

nonstd::expected<EnumDeclarationPayload, std::string> decodeEnumDeclarationPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    EnumDeclarationPayload value;
    if (!readDeclaration(bytes, &value, maxEntries))
        return nonstd::make_unexpected("invalid enum declaration framing or value limit"s);
    if (!validateEnumDeclarationState(value, builtins))
        return nonstd::make_unexpected("invalid enum declaration references"s);
    return value;
}

} // namespace slang::serialization::detail
