// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationUnitRecords.h"

#include "RecordIO.h"
#include "TimeScaleIO.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, CompilationUnitPayload& value,
                 std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, flags, kind;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::CompilationUnit ||
        !readReferenceShape(reader, value.library, RecordDomain::Library, false) ||
        !reader.read(flags, 4) || flags >= 32 || !reader.readZeros(4))
        return false;
    value.usesTimeScale = (flags & 1) != 0;
    value.anyMembers = (flags & 2) != 0;
    TimeScale scale;
    if (!readTimeValue(reader, scale.base, (flags & 4) != 0) ||
        !readTimeValue(reader, scale.precision, (flags & 4) != 0))
        return false;
    if (flags & 4)
        value.timeScale = scale;
    auto readRange = [&](std::optional<CompilationUnitPayload::Range>& output, bool present) {
        CompilationUnitPayload::Range range;
        if (!readId(reader, range.first, true) || !readId(reader, range.second, true))
            return false;
        if (present)
            output = range;
        else if (range.first.value || range.second.value)
            return false;
        return true;
    };
    return readRange(value.unitsRange, (flags & 8) != 0) &&
           readRange(value.precisionRange, (flags & 16) != 0) && !reader.remaining();
}
} // namespace

bool validateCompilationUnitPayload(std::span<const byte> payload) {
    CompilationUnitPayload value;
    std::span<const byte> common;
    return readPayload(payload, value, common);
}

bool validateCompilationUnitState(const CompilationUnitPayload& value,
                                  std::span<const BuiltinReference> builtins) {
    return validateSymbolState(value.common) &&
           WireEnum<ast::SymbolKind>::decode(value.common.kind) ==
               ast::SymbolKind::CompilationUnit &&
           validateReference(value.library, RecordDomain::Library, false, builtins) &&
           validTimeScale(value.timeScale);
}

nonstd::expected<std::vector<byte>, std::string> encodeCompilationUnitPayload(
    const CompilationUnitPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateCompilationUnitState(value, builtins))
        return nonstd::make_unexpected("invalid compilation unit state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    auto library = encodeReference(value.library, RecordDomain::Library, false, builtins);
    bytes.insert(bytes.end(), library->begin(), library->end());
    uint32_t flags = uint32_t(value.usesTimeScale) | (uint32_t(value.anyMembers) << 1) |
                     (uint32_t(value.timeScale.has_value()) << 2) |
                     (uint32_t(value.unitsRange.has_value()) << 3) |
                     (uint32_t(value.precisionRange.has_value()) << 4);
    appendInteger(bytes, flags, 4);
    appendInteger(bytes, 0, 4);
    writeTimeScale(bytes, value.timeScale);
    for (auto range : {value.unitsRange, value.precisionRange}) {
        writeId(bytes, range ? range->first : LocationId{});
        writeId(bytes, range ? range->second : LocationId{});
    }
    return bytes;
}

nonstd::expected<CompilationUnitPayload, std::string> decodeCompilationUnitPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    CompilationUnitPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, value, common) ||
        !validateReference(value.library, RecordDomain::Library, false, builtins))
        return nonstd::make_unexpected("invalid compilation unit payload or library reference"s);
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    return value;
}

} // namespace slang::serialization::detail
