// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SubroutineRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, SubroutinePayload* output,
                 std::span<const byte>& common, uint64_t budget) {
    BinaryReader reader(bytes);
    SubroutinePayload value;
    uint64_t size, kind, lifetime, subroutineKind, visibility, flags, index, cache;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::Subroutine ||
        !readId(reader, value.declaredType) || !reader.read(lifetime, 4) ||
        !WireEnum<ast::VariableLifetime>::decode(uint32_t(lifetime)) ||
        !reader.read(subroutineKind, 4) ||
        !WireEnum<ast::SubroutineKind>::decode(uint32_t(subroutineKind)) ||
        !reader.read(visibility, 4) || !WireEnum<ast::Visibility>::decode(uint32_t(visibility)) ||
        !reader.read(flags, 4) || flags >= (1u << 17) || !reader.read(index, 4) ||
        !reader.read(cache, 1) || cache > 2 || !reader.readZeros(3))
        return false;
    value.lifetime = uint32_t(lifetime);
    value.subroutineKind = uint32_t(subroutineKind);
    value.visibility = uint32_t(visibility);
    value.flags = uint32_t(flags);
    value.outOfBlockIndex = uint32_t(index);
    if (cache)
        value.hasOutputArguments = cache == 2;
    for (auto ref : {&value.returnVariable, &value.thisVariable, &value.body, &value.overrides,
                     &value.prototype}) {
        if (!readReferenceShape(reader, *ref, RecordDomain::Object, true))
            return false;
    }
    if (value.body.tag == ReferenceTag::Builtin)
        return false;
    for (auto list : {&value.arguments, &value.blocks}) {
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

bool validateSubroutinePayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readPayload(bytes, nullptr, common, UINT64_MAX);
}

bool validateSubroutineState(const SubroutinePayload& value,
                             std::span<const BuiltinReference> builtins) {
    if (!validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::Subroutine ||
        !value.declaredType.value || !WireEnum<ast::VariableLifetime>::decode(value.lifetime) ||
        !WireEnum<ast::SubroutineKind>::decode(value.subroutineKind) ||
        !WireEnum<ast::Visibility>::decode(value.visibility) || value.flags >= (1u << 17) ||
        value.body.tag == ReferenceTag::Builtin)
        return false;
    for (auto ref :
         {value.returnVariable, value.thisVariable, value.body, value.overrides, value.prototype})
        if (!validateReference(ref, RecordDomain::Object, true, builtins))
            return false;
    for (auto list : {&value.arguments, &value.blocks})
        for (auto ref : *list)
            if (!validateReference(ref, RecordDomain::Object, false, builtins))
                return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeSubroutinePayload(
    const SubroutinePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateSubroutineState(value, builtins))
        return nonstd::make_unexpected("invalid subroutine state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.declaredType);
    for (uint32_t field : {value.lifetime, value.subroutineKind, value.visibility, value.flags,
                           value.outOfBlockIndex})
        appendInteger(bytes, field, 4);
    appendInteger(bytes, value.hasOutputArguments ? (*value.hasOutputArguments ? 2 : 1) : 0, 1);
    appendInteger(bytes, 0, 3);
    auto writeRef = [&](Reference ref, bool nullable) {
        auto encoded = encodeReference(ref, RecordDomain::Object, nullable, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    };
    for (auto ref :
         {value.returnVariable, value.thisVariable, value.body, value.overrides, value.prototype})
        writeRef(ref, true);
    for (auto list : {&value.arguments, &value.blocks}) {
        appendInteger(bytes, list->size(), 8);
        for (auto ref : *list)
            writeRef(ref, false);
    }
    return bytes;
}

nonstd::expected<SubroutinePayload, std::string> decodeSubroutinePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    SubroutinePayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, &value, common, maxEntries))
        return nonstd::make_unexpected("invalid subroutine payload or list limit"s);
    auto symbol = decodeSymbolPayload(common,
                                      maxEntries - value.arguments.size() - value.blocks.size());
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateSubroutineState(value, builtins))
        return nonstd::make_unexpected("invalid subroutine references"s);
    return value;
}

} // namespace slang::serialization::detail
