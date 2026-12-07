// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SyntaxTreeCodec.h"

namespace slang::serialization::detail {

struct SyntaxTreeCaptureInput {
    ObjectId id;
    const syntax::SyntaxTree* tree;
};

struct CapturedSyntaxTrees {
    std::vector<OwnedRecord> records;
    // Exporter-only maps into the shared wire domains, also used by AST codecs.
    flat_hash_map<const syntax::SyntaxNode*, SyntaxId> syntaxIds;
    flat_hash_map<BufferID, uint64_t> sourceIds;
    flat_hash_map<SourceLocation, LocationId> locationIds;
    flat_hash_map<const SourceLibrary*, LibraryId> libraryIds;
};

// Capture all trees with one syntax / source graph. The caller assigns tree IDs
// from its semantic ObjectTable. Extra nodes and locations are edges discovered
// from materialized AST objects, including objects outside the syntax roots.
// Extra libraries include registration-only libraries with no source occurrences.
SLANG_EXPORT nonstd::expected<CapturedSyntaxTrees, std::string> captureSyntaxTrees(
    const SourceManager& manager, std::span<const SyntaxTreeCaptureInput> trees,
    std::span<const syntax::SyntaxNode* const> extraNodes = {},
    std::span<const SourceLocation> extraLocations = {},
    std::span<const SourceLibrary* const> extraLibraries = {},
    const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
