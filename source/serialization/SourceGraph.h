// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SourceSnapshot.h"

namespace slang::serialization::detail {

// Artifact-local IDs, never packed runtime SourceLocation or BufferID values.
// Zero denotes an absent location; UINT64_MAX denotes SourceLocation::NoLocation.
struct SourceReference {
    uint64_t source = 0;
    uint64_t offset = 0;
};

struct FileSourceRecord {
    FileSnapshot snapshot;
    SourceReference includedFrom;
    uint64_t library = 0;
};

struct MacroSourceRecord {
    SourceReference original;
    SourceReference expansionStart;
    SourceReference expansionEnd;
    std::string name;
    bool isArgument = false;
};

struct SourceGraph {
    // IDs are one-based indices. Dependencies precede their users.
    std::vector<std::variant<FileSourceRecord, MacroSourceRecord>> sources;
    std::vector<SourceLibrary> libraries;
    std::vector<uint64_t> roots;
};

struct SourceGraphLimits {
    size_t maxSources = 1'000'000;
    size_t maxDepth = 1024;
    size_t maxBytes = size_t(1) << 30;
};

struct CapturedSourceGraph {
    SourceGraph graph;
    // Exporter-only identity map; it is not part of the stored graph.
    flat_hash_map<BufferID, uint64_t> sourceIds;

    SLANG_EXPORT nonstd::expected<SourceReference, std::string> getLocation(
        SourceLocation location) const;
};

struct RestoredSourceGraph {
    // Index zero is unused. Debug buffer names are owned by the SourceManager.
    std::vector<BufferID> buffers;
    std::vector<uint64_t> maxOffsets;
    std::vector<BufferID> roots;

    SLANG_EXPORT nonstd::expected<SourceLocation, std::string> getLocation(
        SourceReference location) const;
};

// Capture only the ordered roots and their provenance closure. The caller must
// keep the checkpoint stable while capturing, as with other snapshot operations.
SLANG_EXPORT nonstd::expected<CapturedSourceGraph, std::string> captureSourceGraph(
    const SourceManager& manager, std::span<const BufferID> roots,
    const SourceGraphLimits& limits = {});

// Validates graph references, topology and resource budgets. File metadata is
// additionally checked by the restoration preparation pass before publication.
SLANG_EXPORT nonstd::expected<void, std::string> validateSourceGraph(
    const SourceGraph& graph, const SourceGraphLimits& limits = {},
    std::vector<uint64_t>* locationLimits = nullptr);

// Library objects belong to the receiving Compilation and are indexed like
// graph.libraries. All graph state is validated before publishing any buffers.
SLANG_EXPORT nonstd::expected<RestoredSourceGraph, std::string> restoreSourceGraph(
    SourceManager& manager, const SourceGraph& graph,
    std::span<const SourceLibrary* const> libraries = {}, const SourceGraphLimits& limits = {});

} // namespace slang::serialization::detail
