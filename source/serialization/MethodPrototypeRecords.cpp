// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "MethodPrototypeRecords.h"

#include "MethodFlagsCodec.h"
#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool validCache(const MethodPrototypePayload& value) {
    return (value.subroutineInitialized || value.subroutine.tag == ReferenceTag::Null) &&
           (!value.needsMatchCheck ||
            (value.subroutineInitialized && value.subroutine.tag != ReferenceTag::Null));
}

bool readPayload(std::span<const byte> bytes, MethodPrototypePayload* output,
                 std::span<const byte>& common, uint64_t budget) {
    BinaryReader reader(bytes);
    MethodPrototypePayload value;
    uint64_t size, kind, subroutineKind, visibility, flags;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::MethodPrototype ||
        !readId(reader, value.declaredType) || !reader.read(subroutineKind, 4) ||
        !WireEnum<ast::SubroutineKind>::decode(uint32_t(subroutineKind)) ||
        !reader.read(visibility, 4) || !WireEnum<ast::Visibility>::decode(uint32_t(visibility)) ||
        !reader.read(flags, 4) || !decodeMethodFlags(uint32_t(flags)) ||
        !readBool(reader, value.subroutineInitialized) ||
        !readBool(reader, value.needsMatchCheck) || !reader.readZeros(2) ||
        !readReferenceShape(reader, value.subroutine, RecordDomain::Object, true) ||
        !readReferenceShape(reader, value.overrides, RecordDomain::Object, true) ||
        !validCache(value))
        return false;
    value.subroutineKind = uint32_t(subroutineKind);
    value.visibility = uint32_t(visibility);
    value.flags = uint32_t(flags);
    for (auto list : {&value.arguments, &value.externImplementations}) {
        uint64_t count;
        if (!readCount(reader, count, 16, budget))
            return false;
        for (uint64_t i = 0; i < count; i++) {
            Reference ref;
            if (!readReferenceShape(reader, ref, RecordDomain::Object, false))
                return false;
            if (output)
                list->push_back(ref);
        }
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateMethodPrototypePayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readPayload(bytes, nullptr, common, UINT64_MAX);
}

bool validateMethodPrototypeState(const MethodPrototypePayload& value,
                                  std::span<const BuiltinReference> builtins) {
    if (!validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::MethodPrototype ||
        !value.declaredType.value || !WireEnum<ast::SubroutineKind>::decode(value.subroutineKind) ||
        !WireEnum<ast::Visibility>::decode(value.visibility) || !decodeMethodFlags(value.flags) ||
        !validCache(value) ||
        !validateReference(value.subroutine, RecordDomain::Object, true, builtins) ||
        !validateReference(value.overrides, RecordDomain::Object, true, builtins))
        return false;
    for (auto list : {&value.arguments, &value.externImplementations})
        for (auto ref : *list)
            if (!validateReference(ref, RecordDomain::Object, false, builtins))
                return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeMethodPrototypePayload(
    const MethodPrototypePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateMethodPrototypeState(value, builtins))
        return nonstd::make_unexpected("invalid method prototype state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.declaredType);
    for (uint32_t field : {value.subroutineKind, value.visibility, value.flags})
        appendInteger(bytes, field, 4);
    appendInteger(bytes, value.subroutineInitialized, 1);
    appendInteger(bytes, value.needsMatchCheck, 1);
    appendInteger(bytes, 0, 2);
    auto writeRef = [&](Reference ref, bool nullable) {
        auto encoded = encodeReference(ref, RecordDomain::Object, nullable, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    };
    writeRef(value.subroutine, true);
    writeRef(value.overrides, true);
    for (auto list : {&value.arguments, &value.externImplementations}) {
        appendInteger(bytes, list->size(), 8);
        for (auto ref : *list)
            writeRef(ref, false);
    }
    return bytes;
}

nonstd::expected<MethodPrototypePayload, std::string> decodeMethodPrototypePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    MethodPrototypePayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, &value, common, maxEntries))
        return nonstd::make_unexpected("invalid method prototype payload or list limit"s);
    auto symbol = decodeSymbolPayload(common, maxEntries - value.arguments.size() -
                                                  value.externImplementations.size());
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateMethodPrototypeState(value, builtins))
        return nonstd::make_unexpected("invalid method prototype references"s);
    return value;
}

} // namespace slang::serialization::detail
