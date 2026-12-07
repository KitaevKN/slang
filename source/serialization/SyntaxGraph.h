// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SourceGraph.h"
#include "SyntaxRecords.h"

#include "slang/parsing/Token.h"
#include "slang/util/BumpAllocator.h"

namespace slang::serialization::detail {

// Normalized, owning component graph. IDs are one-based indices within each
// domain; no native pointer or SourceLocation is retained here.
struct SyntaxGraph {
    SourceGraph sources;
    std::vector<SourceReference> locations;
    std::vector<std::string> strings;
    std::vector<SVInt> integers;
    std::vector<SyntaxPayload> syntax;
    std::vector<TokenPayload> tokens;
    std::vector<TriviaPayload> trivia;
    std::vector<SyntaxId> roots;
};

struct SyntaxGraphLimits {
    uint64_t maxObjects = 1'000'000;
    uint64_t maxEdges = 8'000'000;
    uint64_t maxBytes = uint64_t(1) << 30;
    size_t maxDepth = 1024;
    SourceGraphLimits source;
    // Includes allocation history not represented by reachable type records.
    uint32_t maxNominalIds = 1'000'000;
};

struct RestoredSyntaxGraph {
    std::unique_ptr<BumpAllocator> alloc;
    RestoredSourceGraph sources;
    // Index zero is unused. Copies of tokens retain native shared info identity.
    std::vector<syntax::SyntaxNode*> syntax;
    std::vector<parsing::Token> tokens;
    std::vector<parsing::Trivia> trivia;
    std::vector<syntax::SyntaxNode*> roots;
};

struct CapturedSyntaxGraph {
    SyntaxGraph graph;
    // Exporter-only identities for metadata fixups, never stored as native pointers.
    flat_hash_map<const syntax::SyntaxNode*, SyntaxId> syntaxIds;
    flat_hash_map<BufferID, uint64_t> sourceIds;
    std::vector<TokenId> extraTokens;
    std::vector<LocationId> extraLocations;
};

// Metadata may reference nodes and tokens not reachable through root children.
// These share graph identities but do not become compilation-unit roots.
SLANG_EXPORT nonstd::expected<CapturedSyntaxGraph, std::string> captureSyntaxGraph(
    const SourceManager& manager, std::span<const syntax::SyntaxNode* const> roots,
    std::span<const BufferID> sourceRoots, std::span<const syntax::SyntaxNode* const> extraNodes,
    std::span<const parsing::Token> extraTokens, const SyntaxGraphLimits& limits = {},
    std::span<const SourceLocation> extraLocations = {});

SLANG_EXPORT nonstd::expected<SyntaxGraph, std::string> captureSyntaxGraph(
    const SourceManager& manager, std::span<const syntax::SyntaxNode* const> roots,
    std::span<const BufferID> sourceRoots, const SyntaxGraphLimits& limits = {});

SLANG_EXPORT nonstd::expected<void, std::string> validateSyntaxGraph(
    const SyntaxGraph& graph, const SyntaxGraphLimits& limits = {});

SLANG_EXPORT nonstd::expected<RestoredSyntaxGraph, std::string> restoreSyntaxGraph(
    SourceManager& manager, const SyntaxGraph& graph,
    std::span<const SourceLibrary* const> libraries = {}, const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
