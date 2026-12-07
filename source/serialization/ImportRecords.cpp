// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ImportRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool validState(const ImportPayload& value, uint32_t kindCode) {
    auto kind = WireEnum<ast::SymbolKind>::decode(kindCode);
    if (!kind ||
        (*kind != ast::SymbolKind::ExplicitImport && *kind != ast::SymbolKind::WildcardImport) ||
        !value.packageName.value)
        return false;
    if (*kind == ast::SymbolKind::ExplicitImport) {
        if (!value.importName.value)
            return false;
    }
    else if (value.importName.value || value.imported.tag != ReferenceTag::Null)
        return false;
    return (value.initialized || (value.package.tag == ReferenceTag::Null &&
                                  value.imported.tag == ReferenceTag::Null)) &&
           (value.imported.tag == ReferenceTag::Null || value.package.tag != ReferenceTag::Null);
}
bool readPayload(std::span<const byte> bytes, ImportPayload& value, std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, kind;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    return commonReader.read(kind, 4) && readId(reader, value.packageName) &&
           readId(reader, value.importName, true) && readBool(reader, value.initialized) &&
           reader.readZeros(7) &&
           readReferenceShape(reader, value.package, RecordDomain::Object, true) &&
           readReferenceShape(reader, value.imported, RecordDomain::Object, true) &&
           !reader.remaining() && validState(value, uint32_t(kind));
}
} // namespace

bool validateImportPayload(std::span<const byte> bytes) {
    ImportPayload value;
    std::span<const byte> common;
    return readPayload(bytes, value, common);
}

bool validateImportState(const ImportPayload& value, std::span<const BuiltinReference> builtins) {
    return validateSymbolState(value.common) && validState(value, value.common.kind) &&
           validateReference(value.package, RecordDomain::Object, true, builtins) &&
           validateReference(value.imported, RecordDomain::Object, true, builtins);
}

nonstd::expected<std::vector<byte>, std::string> encodeImportPayload(
    const ImportPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateImportState(value, builtins))
        return nonstd::make_unexpected("invalid import state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.packageName);
    writeId(bytes, value.importName);
    appendInteger(bytes, value.initialized, 1);
    appendInteger(bytes, 0, 7);
    for (auto& ref : {value.package, value.imported}) {
        auto encoded = encodeReference(ref, RecordDomain::Object, true, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    return bytes;
}

nonstd::expected<ImportPayload, std::string> decodeImportPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    ImportPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, value, common))
        return nonstd::make_unexpected("invalid import payload"s);
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateImportState(value, builtins))
        return nonstd::make_unexpected("invalid import references"s);
    return value;
}

} // namespace slang::serialization::detail
