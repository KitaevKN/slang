// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ClassPropertyRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"
namespace slang::serialization::detail {
namespace {
constexpr size_t suffixSize = 8;
bool readSuffix(std::span<const byte> bytes, ClassPropertyPayload& value) {
    if (bytes.size() < suffixSize)
        return false;
    BinaryReader reader(bytes.last(suffixSize));
    uint64_t visibility, randMode;
    if (!reader.read(visibility, 4) || !reader.read(randMode, 4) ||
        !WireEnum<ast::Visibility>::decode(uint32_t(visibility)) ||
        !WireEnum<ast::RandMode>::decode(uint32_t(randMode)))
        return false;
    value.visibility = uint32_t(visibility);
    value.randMode = uint32_t(randMode);
    return true;
}
} // namespace
bool validateClassPropertyPayload(std::span<const byte> bytes) {
    ClassPropertyPayload value;
    return readSuffix(bytes, value) &&
           validateVariableFields(bytes.first(bytes.size() - suffixSize),
                                  ast::SymbolKind::ClassProperty);
}
bool validateClassPropertyState(const ClassPropertyPayload& value,
                                std::span<const BuiltinReference> builtins) {
    return validateVariableFields(value, ast::SymbolKind::ClassProperty, builtins) &&
           WireEnum<ast::Visibility>::decode(value.visibility).has_value() &&
           WireEnum<ast::RandMode>::decode(value.randMode).has_value();
}
nonstd::expected<std::vector<byte>, std::string> encodeClassPropertyPayload(
    const ClassPropertyPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateClassPropertyState(value, builtins))
        return nonstd::make_unexpected("invalid class property state"s);
    auto bytes = encodeVariableFields(value, ast::SymbolKind::ClassProperty, builtins);
    if (!bytes)
        return nonstd::make_unexpected(bytes.error());
    appendInteger(*bytes, value.visibility, 4);
    appendInteger(*bytes, value.randMode, 4);
    return bytes;
}
nonstd::expected<ClassPropertyPayload, std::string> decodeClassPropertyPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    ClassPropertyPayload value;
    if (!readSuffix(bytes, value))
        return nonstd::make_unexpected("invalid class property payload"s);
    auto fields = decodeVariableFields(bytes.first(bytes.size() - suffixSize),
                                       ast::SymbolKind::ClassProperty, builtins, maxEntries);
    if (!fields)
        return nonstd::make_unexpected(fields.error());
    static_cast<VariablePayload&>(value) = std::move(*fields);
    return value;
}
} // namespace slang::serialization::detail
