// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PatternVarRecords.h"

#include "RecordIO.h"

#include "slang/ast/Symbol.h"

namespace slang::serialization::detail {
namespace {
constexpr size_t suffixSize = 16;
bool readSuffix(std::span<const byte> bytes, Reference& nextTemp) {
    if (bytes.size() < suffixSize)
        return false;
    BinaryReader reader(bytes.last(suffixSize));
    return readReferenceShape(reader, nextTemp, RecordDomain::Object, true);
}
} // namespace

bool validatePatternVarPayload(std::span<const byte> bytes) {
    Reference nextTemp;
    return readSuffix(bytes, nextTemp) &&
           validateVariableFields(bytes.first(bytes.size() - suffixSize),
                                  ast::SymbolKind::PatternVar);
}

bool validatePatternVarState(const PatternVarPayload& value,
                             std::span<const BuiltinReference> builtins) {
    return validateVariableFields(value, ast::SymbolKind::PatternVar, builtins) &&
           validateReference(value.nextTemp, RecordDomain::Object, true, builtins);
}

nonstd::expected<std::vector<byte>, std::string> encodePatternVarPayload(
    const PatternVarPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validatePatternVarState(value, builtins))
        return nonstd::make_unexpected("invalid pattern variable state"s);
    auto bytes = encodeVariableFields(value, ast::SymbolKind::PatternVar, builtins);
    if (!bytes)
        return nonstd::make_unexpected(bytes.error());
    auto next = encodeReference(value.nextTemp, RecordDomain::Object, true, builtins);
    if (!next)
        return nonstd::make_unexpected(next.error());
    bytes->insert(bytes->end(), next->begin(), next->end());
    return bytes;
}

nonstd::expected<PatternVarPayload, std::string> decodePatternVarPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    PatternVarPayload value;
    if (!readSuffix(bytes, value.nextTemp))
        return nonstd::make_unexpected("invalid pattern variable payload"s);
    auto fields = decodeVariableFields(bytes.first(bytes.size() - suffixSize),
                                       ast::SymbolKind::PatternVar, builtins, maxEntries);
    if (!fields)
        return nonstd::make_unexpected(fields.error());
    static_cast<VariablePayload&>(value) = std::move(*fields);
    if (!validatePatternVarState(value, builtins))
        return nonstd::make_unexpected("invalid pattern variable references"s);
    return value;
}

} // namespace slang::serialization::detail
