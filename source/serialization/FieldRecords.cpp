// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "FieldRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
constexpr size_t suffixSize = 16;
bool readSuffix(std::span<const byte> bytes, FieldPayload& value) {
    if (bytes.size() < suffixSize)
        return false;
    BinaryReader reader(bytes.last(suffixSize));
    uint64_t index, randMode;
    if (!reader.read(value.bitOffset, 8) || !reader.read(index, 4) || !reader.read(randMode, 4) ||
        !WireEnum<ast::RandMode>::decode(uint32_t(randMode)))
        return false;
    value.fieldIndex = uint32_t(index);
    value.randMode = uint32_t(randMode);
    return true;
}
} // namespace

bool validateFieldPayload(std::span<const byte> bytes) {
    FieldPayload value;
    return readSuffix(bytes, value) &&
           validateVariableFields(bytes.first(bytes.size() - suffixSize), ast::SymbolKind::Field);
}

bool validateFieldState(const FieldPayload& value, std::span<const BuiltinReference> builtins) {
    return validateVariableFields(value, ast::SymbolKind::Field, builtins) &&
           WireEnum<ast::RandMode>::decode(value.randMode).has_value();
}

nonstd::expected<std::vector<byte>, std::string> encodeFieldPayload(
    const FieldPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateFieldState(value, builtins))
        return nonstd::make_unexpected("invalid field state"s);
    auto bytes = encodeVariableFields(value, ast::SymbolKind::Field, builtins);
    if (!bytes)
        return nonstd::make_unexpected(bytes.error());
    appendInteger(*bytes, value.bitOffset, 8);
    appendInteger(*bytes, value.fieldIndex, 4);
    appendInteger(*bytes, value.randMode, 4);
    return bytes;
}

nonstd::expected<FieldPayload, std::string> decodeFieldPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    FieldPayload value;
    if (!readSuffix(bytes, value))
        return nonstd::make_unexpected("invalid field payload"s);
    auto fields = decodeVariableFields(bytes.first(bytes.size() - suffixSize),
                                       ast::SymbolKind::Field, builtins, maxEntries);
    if (!fields)
        return nonstd::make_unexpected(fields.error());
    static_cast<VariablePayload&>(value) = std::move(*fields);
    return value;
}

} // namespace slang::serialization::detail
