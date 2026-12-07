// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "slang/text/SourceManager.h"

namespace slang::serialization::detail {

// Owning file-occurrence state. Graph references (includedFrom and library) are
// supplied separately by the graph restorer after remapping their identities.
struct FileSnapshot {
    struct LineDirective {
        std::string name;
        std::string writtenName;
        size_t lineInFile;
        size_t lineOfDirective;
        uint8_t level;
    };

    struct DiagnosticDirective {
        std::string name;
        size_t offset;
        DiagnosticSeverity severity;
        SourceManager::DiagnosticDirectiveInfo::Kind kind;
    };

    std::string name;
    std::filesystem::path fullPath;
    std::filesystem::path directory;
    std::string originalBytes;
    bool appendSentinel = true;
    uint64_t sortKey = 0;
    SourceManager::BufferKind kind = SourceManager::BufferKind::DesignFile;
    std::vector<LineDirective> lineDirectives;
    std::vector<DiagnosticDirective> diagnosticDirectives;
};

// Locations are runtime references in the capturing manager. The graph reader
// must remap all three locations into the destination before restoration.
struct ExpansionSnapshot {
    SourceLocation originalLoc;
    SourceRange expansionRange;
    bool isMacroArg = false;
    std::string macroName;
};

struct SourceGraph;
struct SourceGraphLimits;
struct RestoredSourceGraph;

struct SLANG_EXPORT SourceSnapshotAccess {
    static nonstd::expected<void, std::string> validateFileSnapshot(const FileSnapshot& snapshot);
    static std::optional<FileSnapshot> captureFile(const SourceManager& manager, BufferID buffer);
    static std::optional<ExpansionSnapshot> captureExpansion(const SourceManager& manager,
                                                             BufferID buffer);

    // Reject invalid state before publishing any buffers. This is an internal
    // restoration hook, not the wire decoder or the source graph validator.
    static nonstd::expected<SourceBuffer, std::string> restoreFile(
        SourceManager& manager, const FileSnapshot& snapshot, SourceLocation includedFrom = {},
        const SourceLibrary* library = nullptr);

    static nonstd::expected<SourceLocation, std::string> restoreExpansion(
        SourceManager& manager, const ExpansionSnapshot& snapshot);

    static nonstd::expected<RestoredSourceGraph, std::string> restoreGraph(
        SourceManager& manager, const SourceGraph& graph,
        std::span<const SourceLibrary* const> libraries, const SourceGraphLimits& limits);

private:
    struct PreparedFile {
        SmallVector<char> bytes;
        std::vector<size_t> lineOffsets;
    };
    static nonstd::expected<PreparedFile, std::string> prepareFile(const FileSnapshot& snapshot);
    // The caller holds manager.mutex and has validated all references and limits.
    static SourceBuffer restoreFileImpl(SourceManager& manager, const FileSnapshot& snapshot,
                                        PreparedFile&& prepared, SourceLocation includedFrom,
                                        const SourceLibrary* library);
    // The caller holds manager.mutex. Macro offsets refer to expanded tokens,
    // whose spelling can be longer than the original text (e.g. __FILE__).
    static SourceLocation restoreExpansionImpl(SourceManager& manager,
                                               const ExpansionSnapshot& snapshot);
    static bool isValidLocation(const SourceManager& manager, SourceLocation location);
};

} // namespace slang::serialization::detail
