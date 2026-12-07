// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ClassTypeRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"
namespace slang::serialization::detail {
namespace {
bool validState(const ClassTypePayload& value) {
    return value.flags < 256 && value.canonical.tag == ReferenceTag::Local &&
           value.firstForward.tag != ReferenceTag::Builtin &&
           value.baseConstructorCall.tag != ReferenceTag::Builtin &&
           ((value.flags & 16) || value.baseConstructorCall.tag == ReferenceTag::Null) &&
           ((value.flags & 32) || !value.cachedBitstreamWidth) &&
           ((value.flags & 64) || !(value.flags & 128));
}
bool readPayload(std::span<const byte> bytes, ClassTypePayload* output,
                 std::span<const byte>& common, uint64_t budget) {
    BinaryReader reader(bytes);
    uint64_t size, kind, flags, depth, index;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::ClassType)
        return false;
    ClassTypePayload value;
    for (auto ref : {&value.canonical, &value.genericClass, &value.thisVar, &value.baseClass,
                     &value.baseConstructor, &value.firstForward, &value.baseConstructorCall})
        if (!readReferenceShape(reader, *ref, RecordDomain::Object, ref != &value.canonical))
            return false;
    if (!reader.read(flags, 4) || !reader.read(depth, 4) || !reader.read(index, 4) ||
        !reader.readZeros(4) || !reader.read(value.cachedBitstreamWidth, 8))
        return false;
    value.flags = uint32_t(flags);
    value.specializationDepth = uint32_t(depth);
    value.headerIndex = uint32_t(index);
    if (!validState(value))
        return false;
    for (auto list : {&value.genericParameters, &value.implementsIfaces, &value.declaredIfaces}) {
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
bool validateClassTypePayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readPayload(bytes, nullptr, common, UINT64_MAX);
}
bool validateClassTypeState(const ClassTypePayload& value,
                            std::span<const BuiltinReference> builtins) {
    if (!validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::ClassType ||
        !validState(value))
        return false;
    for (auto ref : {&value.canonical, &value.genericClass, &value.thisVar, &value.baseClass,
                     &value.baseConstructor, &value.firstForward, &value.baseConstructorCall})
        if (!validateReference(*ref, RecordDomain::Object, ref != &value.canonical, builtins))
            return false;
    for (auto list : {&value.genericParameters, &value.implementsIfaces, &value.declaredIfaces})
        for (auto ref : *list)
            if (!validateReference(ref, RecordDomain::Object, false, builtins))
                return false;
    return true;
}
nonstd::expected<std::vector<byte>, std::string> encodeClassTypePayload(
    const ClassTypePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateClassTypeState(value, builtins))
        return nonstd::make_unexpected("invalid class type state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    auto writeRef = [&](Reference ref, bool nullable) {
        auto encoded = encodeReference(ref, RecordDomain::Object, nullable, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    };
    for (auto ref : {&value.canonical, &value.genericClass, &value.thisVar, &value.baseClass,
                     &value.baseConstructor, &value.firstForward, &value.baseConstructorCall})
        writeRef(*ref, ref != &value.canonical);
    for (auto field : {value.flags, value.specializationDepth, value.headerIndex, 0u})
        appendInteger(bytes, field, 4);
    appendInteger(bytes, value.cachedBitstreamWidth, 8);
    for (auto list : {&value.genericParameters, &value.implementsIfaces, &value.declaredIfaces}) {
        appendInteger(bytes, list->size(), 8);
        for (auto ref : *list)
            writeRef(ref, false);
    }
    return bytes;
}
nonstd::expected<ClassTypePayload, std::string> decodeClassTypePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    ClassTypePayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, &value, common, maxEntries))
        return nonstd::make_unexpected("invalid class type payload or list limit"s);
    auto symbol = decodeSymbolPayload(common, maxEntries - value.genericParameters.size() -
                                                  value.implementsIfaces.size() -
                                                  value.declaredIfaces.size());
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateClassTypeState(value, builtins))
        return nonstd::make_unexpected("invalid class type references"s);
    return value;
}
} // namespace slang::serialization::detail
