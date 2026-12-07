// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "RecordReader.h"

namespace slang::serialization::detail {

template<RecordDomain Domain>
struct LocalId {
    uint64_t value = 0;
    bool operator==(const LocalId&) const = default;
};
using StringId = LocalId<RecordDomain::String>;
using ObjectId = LocalId<RecordDomain::Object>;
using SourceBlobId = LocalId<RecordDomain::SourceBlob>;
using SourceId = LocalId<RecordDomain::Source>;
using LocationId = LocalId<RecordDomain::Location>;
using LibraryId = LocalId<RecordDomain::Library>;

// These codes belong to the wire schema, independent of the runtime enums.
enum class SourceFileKind : uint8_t { Design = 1, Library = 2, LibraryMap = 3, Include = 4 };
enum class SourceDiagnosticSeverity : uint8_t {
    Ignored = 0,
    Note = 1,
    Warning = 2,
    Error = 3,
    Fatal = 4
};
enum class SourceDiagnosticKind : uint8_t { Mapping = 0, WaiverBegin = 1, WaiverEnd = 2 };

struct SourceLineDirective {
    StringId name;
    StringId writtenName;
    uint64_t lineInFile = 0;
    uint64_t lineOfDirective = 0;
    uint8_t level = 0;
    bool operator==(const SourceLineDirective&) const = default;
};
struct SourceDiagnosticDirective {
    StringId name;
    uint64_t offset = 0;
    SourceDiagnosticSeverity severity = SourceDiagnosticSeverity::Ignored;
    SourceDiagnosticKind kind = SourceDiagnosticKind::Mapping;
    bool operator==(const SourceDiagnosticDirective&) const = default;
};
struct SourceOccurrencePayload {
    SourceBlobId blob;
    StringId name;
    StringId fullPath;
    StringId directory;
    LocationId includedFrom;
    LibraryId library;
    uint64_t sortKey = 0;
    SourceFileKind kind = SourceFileKind::Design;
    bool appendSentinel = true;
    std::vector<SourceLineDirective> lineDirectives;
    std::vector<SourceDiagnosticDirective> diagnosticDirectives;
    bool operator==(const SourceOccurrencePayload&) const = default;
};
struct MacroExpansionPayload {
    LocationId original;
    LocationId expansionStart;
    LocationId expansionEnd;
    StringId name;
    bool isArgument = false;
    bool operator==(const MacroExpansionPayload&) const = default;
};
struct SourceLocationPayload {
    SourceId source;
    uint64_t offset = 0;
    bool noLocation = false;
    bool operator==(const SourceLocationPayload&) const = default;
};
struct SourceLibraryPayload {
    StringId name;
    int32_t priority = 0;
    bool isDefault = false;
    std::vector<StringId> includeDirs;
    bool operator==(const SourceLibraryPayload&) const = default;
};
struct SourceRootsPayload {
    std::vector<SourceId> roots;
    bool operator==(const SourceRootsPayload&) const = default;
};

// Payload validators allocate nothing. Reference existence/category checks are
// performed against the record index when constructing the source graph.
SLANG_EXPORT bool validateSourceOccurrencePayload(std::span<const byte> payload);
SLANG_EXPORT bool validateMacroExpansionPayload(std::span<const byte> payload);
SLANG_EXPORT bool validateSourceLocationPayload(std::span<const byte> payload);
SLANG_EXPORT bool validateSourceLibraryPayload(std::span<const byte> payload);
SLANG_EXPORT bool validateSourceRootsPayload(std::span<const byte> payload);

SLANG_EXPORT std::vector<byte> encodeSourceOccurrence(const SourceOccurrencePayload& value);
SLANG_EXPORT std::vector<byte> encodeMacroExpansion(const MacroExpansionPayload& value);
SLANG_EXPORT std::vector<byte> encodeSourceLocation(const SourceLocationPayload& value);
SLANG_EXPORT std::vector<byte> encodeSourceLibrary(const SourceLibraryPayload& value);
SLANG_EXPORT std::vector<byte> encodeSourceRoots(const SourceRootsPayload& value);

SLANG_EXPORT nonstd::expected<SourceOccurrencePayload, std::string> decodeSourceOccurrence(
    std::span<const byte> payload, uint64_t maxItems = 1'000'000);
SLANG_EXPORT nonstd::expected<MacroExpansionPayload, std::string> decodeMacroExpansion(
    std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<SourceLocationPayload, std::string> decodeSourceLocation(
    std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<SourceLibraryPayload, std::string> decodeSourceLibrary(
    std::span<const byte> payload, uint64_t maxItems = 1'000'000);
SLANG_EXPORT nonstd::expected<SourceRootsPayload, std::string> decodeSourceRoots(
    std::span<const byte> payload, uint64_t maxItems = 1'000'000);

} // namespace slang::serialization::detail
