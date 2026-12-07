// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PackageRecords.h"

#include "RecordIO.h"
#include "TimeScaleIO.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, PackagePayload* output, std::span<const byte>& common,
                 uint64_t& budget) {
    BinaryReader reader(bytes);
    PackagePayload value;
    uint64_t size, kind, lifetime, flags, count;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::Package ||
        !readReferenceShape(reader, value.defaultNetType, RecordDomain::Object, false) ||
        !reader.read(lifetime, 4) || !WireEnum<ast::VariableLifetime>::decode(uint32_t(lifetime)) ||
        !reader.read(flags, 4) || flags >= 128 || (!(flags & 8) && (flags & 112)) ||
        ((flags & 8) && !(flags & 48)))
        return false;
    value.lifetime = uint32_t(lifetime);
    value.hasExportAll = (flags & 1) != 0;
    value.usesTimeScale = (flags & 2) != 0;
    TimeScale scale;
    if (!readTimeValue(reader, scale.base, (flags & 4) != 0) ||
        !readTimeValue(reader, scale.precision, (flags & 4) != 0))
        return false;
    if (flags & 4)
        value.timeScale = scale;
    if (!readCount(reader, count, 8, budget) || bool(count) != bool(flags & 8))
        return false;
    if (flags & 8) {
        value.exports.emplace();
        value.exports->resolved = (flags & 64) != 0;
    }
    for (uint64_t i = 0; i < count; i++) {
        SyntaxId node;
        if (!readId(reader, node))
            return false;
        if (output)
            value.exports->declarations.push_back(node);
    }
    for (uint64_t flag : {uint64_t(16), uint64_t(32)}) {
        if (!readCount(reader, count, 24, budget) || (count && (!(flags & flag) || !(flags & 64))))
            return false;
        std::vector<ScopePayload::Name> names;
        for (uint64_t i = 0; i < count; i++) {
            ScopePayload::Name name;
            if (!readId(reader, name.name) ||
                !readReferenceShape(reader, name.symbol, RecordDomain::Object, false))
                return false;
            if (output)
                names.push_back(name);
        }
        if (output && (flags & flag)) {
            auto& target = flag == 16 ? value.exports->explicitSymbols
                                      : value.exports->wildcardPackages;
            target = std::move(names);
        }
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validatePackagePayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    uint64_t budget = UINT64_MAX;
    return readPayload(bytes, nullptr, common, budget);
}
bool validatePackageState(const PackagePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::Package ||
        !WireEnum<ast::VariableLifetime>::decode(value.lifetime) ||
        !validTimeScale(value.timeScale) ||
        !validateReference(value.defaultNetType, RecordDomain::Object, false, builtins))
        return false;
    if (value.exports) {
        auto& data = *value.exports;
        if (data.declarations.empty() || (!data.explicitSymbols && !data.wildcardPackages))
            return false;
        for (auto node : data.declarations)
            if (!node.value)
                return false;
        for (auto map : {&data.explicitSymbols, &data.wildcardPackages}) {
            if (*map) {
                if (!data.resolved && !(**map).empty())
                    return false;
                for (auto& name : **map)
                    if (!name.name.value ||
                        !validateReference(name.symbol, RecordDomain::Object, false, builtins))
                        return false;
            }
        }
    }
    return true;
}
nonstd::expected<std::vector<byte>, std::string> encodePackagePayload(
    const PackagePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validatePackageState(value, builtins))
        return nonstd::make_unexpected("invalid package state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    auto net = encodeReference(value.defaultNetType, RecordDomain::Object, false, builtins);
    bytes.insert(bytes.end(), net->begin(), net->end());
    appendInteger(bytes, value.lifetime, 4);
    uint32_t flags = uint32_t(value.hasExportAll) | (uint32_t(value.usesTimeScale) << 1) |
                     (uint32_t(value.timeScale.has_value()) << 2);
    if (value.exports) {
        auto& data = *value.exports;
        flags |= 8 | (uint32_t(data.explicitSymbols.has_value()) << 4) |
                 (uint32_t(data.wildcardPackages.has_value()) << 5) |
                 (uint32_t(data.resolved) << 6);
    }
    appendInteger(bytes, flags, 4);
    writeTimeScale(bytes, value.timeScale);
    appendInteger(bytes, value.exports ? value.exports->declarations.size() : 0, 8);
    if (value.exports)
        for (auto node : value.exports->declarations)
            writeId(bytes, node);
    for (bool wildcard : {false, true}) {
        const std::vector<ScopePayload::Name>* names = nullptr;
        if (value.exports) {
            auto& map = wildcard ? value.exports->wildcardPackages : value.exports->explicitSymbols;
            if (map)
                names = &*map;
        }
        appendInteger(bytes, names ? names->size() : 0, 8);
        if (names) {
            for (auto& name : *names) {
                writeId(bytes, name.name);
                auto ref = encodeReference(name.symbol, RecordDomain::Object, false, builtins);
                bytes.insert(bytes.end(), ref->begin(), ref->end());
            }
        }
    }
    return bytes;
}
nonstd::expected<PackagePayload, std::string> decodePackagePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    PackagePayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, &value, common, maxEntries))
        return nonstd::make_unexpected("invalid package payload or entry limit"s);
    auto symbol = decodeSymbolPayload(common, maxEntries);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validatePackageState(value, builtins))
        return nonstd::make_unexpected("invalid package references"s);
    return value;
}
} // namespace slang::serialization::detail
