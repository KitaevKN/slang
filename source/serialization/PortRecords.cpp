// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PortRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool validCaches(const PortPayload& value) {
    return value.flags < 4 && ((value.initializer.tag == ReferenceTag::Null &&
                                value.internalExpr.tag == ReferenceTag::Null) ||
                               value.type.tag != ReferenceTag::Null);
}
bool readPayload(std::span<const byte> bytes, PortPayload& value, std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, kind, direction, flags;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::Port)
        return false;
    for (auto ref : {&value.internalSymbol, &value.type, &value.initializer, &value.internalExpr}) {
        if (!readReferenceShape(reader, *ref, RecordDomain::Object, true))
            return false;
        if ((ref == &value.initializer || ref == &value.internalExpr) &&
            ref->tag == ReferenceTag::Builtin)
            return false;
    }
    if (!readId(reader, value.externalLoc, true) ||
        !readId(reader, value.initializerSyntax, true) ||
        !readId(reader, value.initializerLoc, true) || !reader.read(direction, 4) ||
        !WireEnum<ast::ArgumentDirection>::decode(uint32_t(direction)) || !reader.read(flags, 4) ||
        reader.remaining())
        return false;
    value.direction = uint32_t(direction);
    value.flags = uint32_t(flags);
    return validCaches(value);
}
} // namespace
bool validatePortPayload(std::span<const byte> bytes) {
    PortPayload value;
    std::span<const byte> common;
    return readPayload(bytes, value, common);
}
bool validatePortState(const PortPayload& value, std::span<const BuiltinReference> builtins) {
    return validateSymbolState(value.common) &&
           WireEnum<ast::SymbolKind>::decode(value.common.kind) == ast::SymbolKind::Port &&
           WireEnum<ast::ArgumentDirection>::decode(value.direction).has_value() &&
           validCaches(value) &&
           validateReference(value.internalSymbol, RecordDomain::Object, true, builtins) &&
           validateReference(value.type, RecordDomain::Object, true, builtins) &&
           validateReference(value.initializer, RecordDomain::Object, true, {}) &&
           validateReference(value.internalExpr, RecordDomain::Object, true, {});
}
nonstd::expected<std::vector<byte>, std::string> encodePortPayload(
    const PortPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validatePortState(value, builtins))
        return nonstd::make_unexpected("invalid port state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    for (auto ref : {&value.internalSymbol, &value.type, &value.initializer, &value.internalExpr}) {
        auto encoded = encodeReference(*ref, RecordDomain::Object, true, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    writeId(bytes, value.externalLoc);
    writeId(bytes, value.initializerSyntax);
    writeId(bytes, value.initializerLoc);
    appendInteger(bytes, value.direction, 4);
    appendInteger(bytes, value.flags, 4);
    return bytes;
}
nonstd::expected<PortPayload, std::string> decodePortPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    PortPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, value, common))
        return nonstd::make_unexpected("invalid port payload"s);
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validatePortState(value, builtins))
        return nonstd::make_unexpected("invalid port references"s);
    return value;
}
} // namespace slang::serialization::detail
