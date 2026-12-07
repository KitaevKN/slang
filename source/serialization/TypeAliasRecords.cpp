// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TypeAliasRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, TypeAliasPayload& value,
                 std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, kind, visibility;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::TypeAlias ||
        !readId(reader, value.targetType) ||
        !readReferenceShape(reader, value.canonical, RecordDomain::Object, true) ||
        !readReferenceShape(reader, value.firstForward, RecordDomain::Object, true) ||
        value.firstForward.tag == ReferenceTag::Builtin || !reader.read(visibility, 4) ||
        !WireEnum<ast::Visibility>::decode(uint32_t(visibility)) ||
        !readBool(reader, value.declaredInterfaceBased) || !reader.readZeros(3) ||
        reader.remaining())
        return false;
    value.visibility = uint32_t(visibility);
    return true;
}
} // namespace

bool validateTypeAliasPayload(std::span<const byte> bytes) {
    TypeAliasPayload value;
    std::span<const byte> common;
    return readPayload(bytes, value, common);
}

bool validateTypeAliasState(const TypeAliasPayload& value,
                            std::span<const BuiltinReference> builtins) {
    return validateSymbolState(value.common) &&
           WireEnum<ast::SymbolKind>::decode(value.common.kind) == ast::SymbolKind::TypeAlias &&
           value.targetType.value && WireEnum<ast::Visibility>::decode(value.visibility) &&
           validateReference(value.canonical, RecordDomain::Object, true, builtins) &&
           validateReference(value.firstForward, RecordDomain::Object, true, builtins) &&
           value.firstForward.tag != ReferenceTag::Builtin;
}

nonstd::expected<std::vector<byte>, std::string> encodeTypeAliasPayload(
    const TypeAliasPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateTypeAliasState(value, builtins))
        return nonstd::make_unexpected("invalid type alias state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.targetType);
    for (auto& ref : {value.canonical, value.firstForward}) {
        auto encoded = encodeReference(ref, RecordDomain::Object, true, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    appendInteger(bytes, value.visibility, 4);
    appendInteger(bytes, value.declaredInterfaceBased, 1);
    appendInteger(bytes, 0, 3);
    return bytes;
}

nonstd::expected<TypeAliasPayload, std::string> decodeTypeAliasPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    TypeAliasPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, value, common))
        return nonstd::make_unexpected("invalid type alias payload"s);
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateTypeAliasState(value, builtins))
        return nonstd::make_unexpected("invalid type alias references"s);
    return value;
}

} // namespace slang::serialization::detail
