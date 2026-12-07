// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SourceGraphCodec.h"
#include "SyntaxGraph.h"

namespace slang::serialization::detail {

struct EncodedSyntaxGraph {
    std::vector<OwnedRecord> records;
    // The enclosing unit/tree metadata must persist these root IDs.
    std::vector<SyntaxId> roots;
    // Normalized IDs -> shared wire IDs, with index zero unused.
    std::vector<StringId> strings;
    std::vector<LocationId> locations;
    std::vector<StringId> extraStrings;
};

struct DecodedSyntaxGraph {
    SyntaxGraph graph;
    // Retained for parser/preprocessor and later semantic metadata fixups.
    std::array<flat_hash_map<uint64_t, uint64_t>, 13> ids;
    SLANG_EXPORT nonstd::expected<uint64_t, std::string> getLocalId(RecordDomain domain,
                                                                    uint64_t wireId) const;
};

SLANG_EXPORT nonstd::expected<EncodedSyntaxGraph, std::string> encodeSyntaxGraph(
    const SyntaxGraph& graph, const SyntaxGraphLimits& limits = {},
    std::span<const std::string_view> extraStrings = {});

// Component decoding only: root IDs come from enclosing metadata, and this does
// not establish compatibility, ready SyntaxTree metadata or RegisteredUnit validity.
SLANG_EXPORT nonstd::expected<DecodedSyntaxGraph, std::string> decodeSyntaxGraph(
    const RecordTableView& view, std::span<const SyntaxId> roots,
    const SyntaxGraphLimits& limits = {});

SLANG_EXPORT nonstd::expected<DecodedSyntaxGraph, std::string> decodeSyntaxGraph(
    std::span<const byte> bytes, std::span<const SyntaxId> roots,
    const ContainerLimits& containerLimits = {}, const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
