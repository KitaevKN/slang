// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SourceRecords.h"

#include "RecordIO.h"
#include <bit>

namespace slang::serialization::detail {
namespace {

bool readOccurrence(std::span<const byte> payload, SourceOccurrencePayload* result,
                    uint64_t budget) {
    BinaryReader reader(payload);
    SourceOccurrencePayload value;
    uint64_t kind, count;
    if (!readId(reader, value.blob) || !readId(reader, value.name) ||
        !readId(reader, value.fullPath) || !readId(reader, value.directory) ||
        !readId(reader, value.includedFrom, true) || !readId(reader, value.library, true) ||
        !reader.read(value.sortKey, 8) || !reader.read(kind, 1) || kind < 1 || kind > 4 ||
        !readBool(reader, value.appendSentinel) || !reader.readZeros(6) ||
        !readCount(reader, count, 40, budget))
        return false;
    value.kind = SourceFileKind(kind);
    if (result)
        value.lineDirectives.reserve(size_t(count));
    uint64_t previousLine = 0;
    for (uint64_t i = 0; i < count; i++) {
        SourceLineDirective directive;
        uint64_t level;
        if (!readId(reader, directive.name) || !readId(reader, directive.writtenName) ||
            !reader.read(directive.lineInFile, 8) || !directive.lineInFile ||
            directive.lineInFile < previousLine || !reader.read(directive.lineOfDirective, 8) ||
            !reader.read(level, 1) || level > 2 || !reader.readZeros(7))
            return false;
        previousLine = directive.lineInFile;
        directive.level = uint8_t(level);
        if (result)
            value.lineDirectives.push_back(directive);
    }
    if (!readCount(reader, count, 24, budget))
        return false;
    if (result)
        value.diagnosticDirectives.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        SourceDiagnosticDirective directive;
        uint64_t severity, directiveKind;
        if (!readId(reader, directive.name) || !reader.read(directive.offset, 8) ||
            !reader.read(severity, 1) || severity > 4 || !reader.read(directiveKind, 1) ||
            directiveKind > 2 || !reader.readZeros(6))
            return false;
        directive.severity = SourceDiagnosticSeverity(severity);
        directive.kind = SourceDiagnosticKind(directiveKind);
        if (result)
            value.diagnosticDirectives.push_back(directive);
    }
    if (reader.remaining())
        return false;
    if (result)
        *result = std::move(value);
    return true;
}

bool readMacro(std::span<const byte> payload, MacroExpansionPayload* result) {
    BinaryReader reader(payload);
    MacroExpansionPayload value;
    if (!readId(reader, value.original) || !readId(reader, value.expansionStart) ||
        !readId(reader, value.expansionEnd) || !readId(reader, value.name) ||
        !readBool(reader, value.isArgument) || !reader.readZeros(7) || reader.remaining())
        return false;
    if (result)
        *result = value;
    return true;
}

bool readLocation(std::span<const byte> payload, SourceLocationPayload* result) {
    BinaryReader reader(payload);
    SourceLocationPayload value;
    if (!readId(reader, value.source, true) || !reader.read(value.offset, 8) ||
        !readBool(reader, value.noLocation) || !reader.readZeros(7) || reader.remaining())
        return false;
    if (value.noLocation ? (value.source.value || value.offset) : !value.source.value)
        return false;
    if (result)
        *result = value;
    return true;
}

bool readLibrary(std::span<const byte> payload, SourceLibraryPayload* result, uint64_t budget) {
    BinaryReader reader(payload);
    SourceLibraryPayload value;
    uint64_t priority, count;
    if (!readId(reader, value.name) || !reader.read(priority, 4) ||
        !readBool(reader, value.isDefault) || !reader.readZeros(3) ||
        !readCount(reader, count, 8, budget))
        return false;
    value.priority = std::bit_cast<int32_t>(uint32_t(priority));
    if (result)
        value.includeDirs.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        StringId id;
        if (!readId(reader, id))
            return false;
        if (result)
            value.includeDirs.push_back(id);
    }
    if (reader.remaining())
        return false;
    if (result)
        *result = std::move(value);
    return true;
}

bool readRoots(std::span<const byte> payload, SourceRootsPayload* result, uint64_t budget) {
    BinaryReader reader(payload);
    uint64_t count;
    if (!readCount(reader, count, 8, budget))
        return false;
    SourceRootsPayload value;
    if (result)
        value.roots.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        SourceId id;
        if (!readId(reader, id))
            return false;
        if (result)
            value.roots.push_back(id);
    }
    if (reader.remaining())
        return false;
    if (result)
        *result = std::move(value);
    return true;
}
} // namespace

bool validateSourceOccurrencePayload(std::span<const byte> payload) {
    return readOccurrence(payload, nullptr, UINT64_MAX);
}
bool validateMacroExpansionPayload(std::span<const byte> payload) {
    return readMacro(payload, nullptr);
}
bool validateSourceLocationPayload(std::span<const byte> payload) {
    return readLocation(payload, nullptr);
}
bool validateSourceLibraryPayload(std::span<const byte> payload) {
    return readLibrary(payload, nullptr, UINT64_MAX);
}
bool validateSourceRootsPayload(std::span<const byte> payload) {
    return readRoots(payload, nullptr, UINT64_MAX);
}

std::vector<byte> encodeSourceOccurrence(const SourceOccurrencePayload& value) {
    std::vector<byte> bytes;
    writeId(bytes, value.blob);
    writeId(bytes, value.name);
    writeId(bytes, value.fullPath);
    writeId(bytes, value.directory);
    writeId(bytes, value.includedFrom);
    writeId(bytes, value.library);
    appendInteger(bytes, value.sortKey, 8);
    appendInteger(bytes, uint8_t(value.kind), 1);
    appendInteger(bytes, value.appendSentinel, 1);
    bytes.insert(bytes.end(), 6, byte{0});
    appendInteger(bytes, value.lineDirectives.size(), 8);
    for (auto& directive : value.lineDirectives) {
        writeId(bytes, directive.name);
        writeId(bytes, directive.writtenName);
        appendInteger(bytes, directive.lineInFile, 8);
        appendInteger(bytes, directive.lineOfDirective, 8);
        appendInteger(bytes, directive.level, 1);
        bytes.insert(bytes.end(), 7, byte{0});
    }
    appendInteger(bytes, value.diagnosticDirectives.size(), 8);
    for (auto& directive : value.diagnosticDirectives) {
        writeId(bytes, directive.name);
        appendInteger(bytes, directive.offset, 8);
        appendInteger(bytes, uint8_t(directive.severity), 1);
        appendInteger(bytes, uint8_t(directive.kind), 1);
        bytes.insert(bytes.end(), 6, byte{0});
    }
    return bytes;
}

std::vector<byte> encodeMacroExpansion(const MacroExpansionPayload& value) {
    std::vector<byte> bytes;
    writeId(bytes, value.original);
    writeId(bytes, value.expansionStart);
    writeId(bytes, value.expansionEnd);
    writeId(bytes, value.name);
    appendInteger(bytes, value.isArgument, 1);
    bytes.insert(bytes.end(), 7, byte{0});
    return bytes;
}

std::vector<byte> encodeSourceLocation(const SourceLocationPayload& value) {
    std::vector<byte> bytes;
    writeId(bytes, value.source);
    appendInteger(bytes, value.offset, 8);
    appendInteger(bytes, value.noLocation, 1);
    bytes.insert(bytes.end(), 7, byte{0});
    return bytes;
}

std::vector<byte> encodeSourceLibrary(const SourceLibraryPayload& value) {
    std::vector<byte> bytes;
    writeId(bytes, value.name);
    appendInteger(bytes, std::bit_cast<uint32_t>(value.priority), 4);
    appendInteger(bytes, value.isDefault, 1);
    bytes.insert(bytes.end(), 3, byte{0});
    appendInteger(bytes, value.includeDirs.size(), 8);
    for (auto id : value.includeDirs)
        writeId(bytes, id);
    return bytes;
}

std::vector<byte> encodeSourceRoots(const SourceRootsPayload& value) {
    std::vector<byte> bytes;
    appendInteger(bytes, value.roots.size(), 8);
    for (auto id : value.roots)
        writeId(bytes, id);
    return bytes;
}

nonstd::expected<SourceOccurrencePayload, std::string> decodeSourceOccurrence(
    std::span<const byte> payload, uint64_t maxItems) {
    SourceOccurrencePayload result;
    if (!readOccurrence(payload, &result, maxItems))
        return nonstd::make_unexpected(std::string("invalid source occurrence payload"));
    return result;
}
nonstd::expected<MacroExpansionPayload, std::string> decodeMacroExpansion(
    std::span<const byte> payload) {
    MacroExpansionPayload result;
    if (!readMacro(payload, &result))
        return nonstd::make_unexpected(std::string("invalid macro expansion payload"));
    return result;
}
nonstd::expected<SourceLocationPayload, std::string> decodeSourceLocation(
    std::span<const byte> payload) {
    SourceLocationPayload result;
    if (!readLocation(payload, &result))
        return nonstd::make_unexpected(std::string("invalid source location payload"));
    return result;
}
nonstd::expected<SourceLibraryPayload, std::string> decodeSourceLibrary(
    std::span<const byte> payload, uint64_t maxItems) {
    SourceLibraryPayload result;
    if (!readLibrary(payload, &result, maxItems))
        return nonstd::make_unexpected(std::string("invalid source library payload"));
    return result;
}
nonstd::expected<SourceRootsPayload, std::string> decodeSourceRoots(std::span<const byte> payload,
                                                                    uint64_t maxItems) {
    SourceRootsPayload result;
    if (!readRoots(payload, &result, maxItems))
        return nonstd::make_unexpected(std::string("invalid source roots payload"));
    return result;
}

} // namespace slang::serialization::detail
