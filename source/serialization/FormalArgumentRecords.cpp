// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "FormalArgumentRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
constexpr size_t suffixSize = 48;

bool readSuffix(std::span<const byte> bytes, FormalArgumentPayload& value) {
    if (bytes.size() < suffixSize)
        return false;
    BinaryReader reader(bytes.last(suffixSize));
    uint64_t direction;
    if (!reader.read(direction, 4) ||
        !WireEnum<ast::ArgumentDirection>::decode(uint32_t(direction)) || !reader.readZeros(4) ||
        !readReferenceShape(reader, value.mergedVariable, RecordDomain::Object, true) ||
        !readId(reader, value.defaultSyntax, true) ||
        !readReferenceShape(reader, value.defaultValue, RecordDomain::Object, true) ||
        value.defaultValue.tag == ReferenceTag::Builtin)
        return false;
    value.direction = uint32_t(direction);
    return true;
}
} // namespace

bool validateFormalArgumentPayload(std::span<const byte> bytes) {
    FormalArgumentPayload value;
    return readSuffix(bytes, value) &&
           validateVariableFields(bytes.first(bytes.size() - suffixSize),
                                  ast::SymbolKind::FormalArgument);
}

bool validateFormalArgumentState(const FormalArgumentPayload& value,
                                 std::span<const BuiltinReference> builtins) {
    return validateVariableFields(value, ast::SymbolKind::FormalArgument, builtins) &&
           WireEnum<ast::ArgumentDirection>::decode(value.direction).has_value() &&
           validateReference(value.mergedVariable, RecordDomain::Object, true, builtins) &&
           validateReference(value.defaultValue, RecordDomain::Object, true, builtins) &&
           value.defaultValue.tag != ReferenceTag::Builtin;
}

nonstd::expected<std::vector<byte>, std::string> encodeFormalArgumentPayload(
    const FormalArgumentPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateFormalArgumentState(value, builtins))
        return nonstd::make_unexpected("invalid formal argument state"s);
    auto bytes = encodeVariableFields(value, ast::SymbolKind::FormalArgument, builtins);
    if (!bytes)
        return nonstd::make_unexpected(bytes.error());
    appendInteger(*bytes, value.direction, 4);
    appendInteger(*bytes, 0, 4);
    auto merged = encodeReference(value.mergedVariable, RecordDomain::Object, true, builtins);
    bytes->insert(bytes->end(), merged->begin(), merged->end());
    writeId(*bytes, value.defaultSyntax);
    auto expression = encodeReference(value.defaultValue, RecordDomain::Object, true, builtins);
    bytes->insert(bytes->end(), expression->begin(), expression->end());
    return bytes;
}

nonstd::expected<FormalArgumentPayload, std::string> decodeFormalArgumentPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    FormalArgumentPayload value;
    if (!readSuffix(bytes, value))
        return nonstd::make_unexpected("invalid formal argument payload"s);
    auto fields = decodeVariableFields(bytes.first(bytes.size() - suffixSize),
                                       ast::SymbolKind::FormalArgument, builtins, maxEntries);
    if (!fields)
        return nonstd::make_unexpected(fields.error());
    static_cast<VariablePayload&>(value) = std::move(*fields);
    if (!validateFormalArgumentState(value, builtins))
        return nonstd::make_unexpected("invalid formal argument references"s);
    return value;
}

} // namespace slang::serialization::detail
