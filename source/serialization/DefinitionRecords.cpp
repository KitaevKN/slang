// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DefinitionRecords.h"

#include "RecordIO.h"
#include "TimeScaleIO.h"

namespace slang::serialization::detail {
namespace {
bool validEnums(const DefinitionPayload& value) {
    return WireEnum<ast::DefinitionKind>::decode(value.kind).has_value() &&
           WireEnum<ast::VariableLifetime>::decode(value.lifetime).has_value() &&
           WireEnum<ast::UnconnectedDrive>::decode(value.unconnectedDrive).has_value();
}

bool readPayload(std::span<const byte> bytes, DefinitionPayload& value, bool populate,
                 std::span<const BuiltinReference> builtins, uint64_t budget) {
    BinaryReader reader(bytes);
    uint64_t size, encoded, flags, count;
    std::span<const byte> common;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader symbolReader(common);
    if (!symbolReader.read(encoded, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(encoded)) != ast::SymbolKind::Definition)
        return false;
    if (populate) {
        auto decoded = decodeSymbolPayload(common, budget);
        if (!decoded)
            return false;
        budget -= decoded->attributes.size();
        value.common = std::move(*decoded);
    }
    for (auto [ref, domain, nullable] :
         {std::tuple(&value.parent, RecordDomain::Object, false),
          std::tuple(&value.defaultNetType, RecordDomain::Object, false),
          std::tuple(&value.library, RecordDomain::Library, false),
          std::tuple(&value.syntaxTree, RecordDomain::Object, true)}) {
        if (!readReferenceShape(reader, *ref, domain, nullable) ||
            (populate && !validateReference(*ref, domain, nullable, builtins)))
            return false;
    }
    if (value.syntaxTree.tag == ReferenceTag::Builtin)
        return false;
    for (auto field : {&value.index, &value.kind, &value.lifetime, &value.unconnectedDrive}) {
        if (!reader.read(encoded, 4))
            return false;
        *field = uint32_t(encoded);
    }
    if (!validEnums(value) || !reader.read(flags, 4) || flags >= 8 || !reader.readZeros(4))
        return false;
    value.cellDefine = (flags & 1) != 0;
    value.hasNonAnsiPorts = (flags & 2) != 0;
    TimeScale scale;
    if (!readTimeValue(reader, scale.base, (flags & 4) != 0) ||
        !readTimeValue(reader, scale.precision, (flags & 4) != 0) ||
        !readId(reader, value.portList, true) || !readId(reader, value.externHeader, true) ||
        !readCount(reader, count, 88, budget))
        return false;
    if (flags & 4)
        value.timeScale = scale;
    if (populate)
        value.parameters.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        std::span<const byte> parameter;
        if (!reader.read(size, 8) || !reader.readBytes(size, parameter) ||
            !validateParameterPayload(parameter))
            return false;
        if (populate) {
            auto decoded = decodeParameterPayload(parameter, builtins, budget);
            if (!decoded)
                return false;
            budget -= decoded->attributes.size();
            value.parameters.push_back(std::move(*decoded));
        }
    }
    if (!readCount(reader, count, 8, budget))
        return false;
    if (populate)
        value.modports.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        StringId name;
        if (!readId(reader, name))
            return false;
        if (populate)
            value.modports.push_back(name);
    }
    if (!readCount(reader, count, 48, budget))
        return false;
    if (populate)
        value.binds.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        BindPayload bind;
        uint64_t libraries;
        if (!readId(reader, bind.syntax) || !readId(reader, bind.configRule, true) ||
            !readId(reader, bind.configBlock, true) ||
            !readId(reader, bind.instantiationDefinition, true) ||
            !readBool(reader, bind.isNewConfigRoot) || !reader.readZeros(7) ||
            !readCount(reader, libraries, 16, budget))
            return false;
        if (populate)
            bind.libraries.reserve(size_t(libraries));
        for (uint64_t j = 0; j < libraries; j++) {
            Reference ref;
            if (!readReferenceShape(reader, ref, RecordDomain::Library, false) ||
                (populate && !validateReference(ref, RecordDomain::Library, false, builtins)))
                return false;
            if (populate)
                bind.libraries.push_back(ref);
        }
        if (populate)
            value.binds.push_back(std::move(bind));
    }
    return !reader.remaining();
}
} // namespace

bool validateDefinitionPayload(std::span<const byte> bytes) {
    DefinitionPayload value;
    return readPayload(bytes, value, false, {}, UINT64_MAX);
}

bool validateDefinitionState(const DefinitionPayload& value,
                             std::span<const BuiltinReference> builtins) {
    if (!validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::Definition ||
        !validEnums(value) || !validTimeScale(value.timeScale) ||
        !validateReference(value.parent, RecordDomain::Object, false, builtins) ||
        !validateReference(value.defaultNetType, RecordDomain::Object, false, builtins) ||
        !validateReference(value.library, RecordDomain::Library, false, builtins) ||
        !validateReference(value.syntaxTree, RecordDomain::Object, true, builtins) ||
        value.syntaxTree.tag == ReferenceTag::Builtin)
        return false;
    for (auto& parameter : value.parameters)
        if (!validateParameterState(parameter, builtins))
            return false;
    for (auto name : value.modports)
        if (!name.value)
            return false;
    for (auto& bind : value.binds) {
        if (!bind.syntax.value)
            return false;
        for (auto library : bind.libraries)
            if (!validateReference(library, RecordDomain::Library, false, builtins))
                return false;
    }
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeDefinitionPayload(
    const DefinitionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateDefinitionState(value, builtins))
        return nonstd::make_unexpected("invalid definition state"s);
    auto common = encodeSymbolPayload(value.common);
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    for (auto [ref, domain, nullable] :
         {std::tuple(value.parent, RecordDomain::Object, false),
          std::tuple(value.defaultNetType, RecordDomain::Object, false),
          std::tuple(value.library, RecordDomain::Library, false),
          std::tuple(value.syntaxTree, RecordDomain::Object, true)}) {
        auto encoded = encodeReference(ref, domain, nullable, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    for (auto field : {value.index, value.kind, value.lifetime, value.unconnectedDrive})
        appendInteger(bytes, field, 4);
    appendInteger(bytes,
                  uint32_t(value.cellDefine) | (uint32_t(value.hasNonAnsiPorts) << 1) |
                      (uint32_t(value.timeScale.has_value()) << 2),
                  4);
    appendInteger(bytes, 0, 4);
    writeTimeScale(bytes, value.timeScale);
    writeId(bytes, value.portList);
    writeId(bytes, value.externHeader);
    appendInteger(bytes, value.parameters.size(), 8);
    for (auto& parameter : value.parameters) {
        auto encoded = encodeParameterPayload(parameter, builtins);
        appendInteger(bytes, encoded->size(), 8);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    appendInteger(bytes, value.modports.size(), 8);
    for (auto name : value.modports)
        writeId(bytes, name);
    appendInteger(bytes, value.binds.size(), 8);
    for (auto& bind : value.binds) {
        writeId(bytes, bind.syntax);
        writeId(bytes, bind.configRule);
        writeId(bytes, bind.configBlock);
        writeId(bytes, bind.instantiationDefinition);
        appendInteger(bytes, bind.isNewConfigRoot, 1);
        bytes.insert(bytes.end(), 7, byte{0});
        appendInteger(bytes, bind.libraries.size(), 8);
        for (auto ref : bind.libraries) {
            auto encoded = encodeReference(ref, RecordDomain::Library, false, builtins);
            bytes.insert(bytes.end(), encoded->begin(), encoded->end());
        }
    }
    return bytes;
}

nonstd::expected<DefinitionPayload, std::string> decodeDefinitionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    DefinitionPayload value;
    if (!readPayload(bytes, value, true, builtins, maxEntries))
        return nonstd::make_unexpected("invalid definition payload or entry limit"s);
    return value;
}

} // namespace slang::serialization::detail
