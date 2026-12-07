// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "RecordWriter.h"
#include "SourceGraph.h"
#include "SourceRecords.h"

namespace slang::serialization::detail {

struct OwnedRecord {
    RecordKind kind;
    uint64_t id;
    std::vector<byte> payload;
};

struct EncodedSourceGraph {
    std::vector<OwnedRecord> records;
    // IDs corresponding to the caller's extra locations, in caller order.
    std::vector<LocationId> locations;
};

struct DecodedSourceGraph {
    SourceGraph graph;
    // Wire IDs need not be dense or topologically ordered. These maps retain
    // their identity for fixups into the normalized graph and its runtime map.
    flat_hash_map<uint64_t, uint64_t> sourceIds;
    flat_hash_map<uint64_t, uint64_t> libraryIds;
    flat_hash_map<uint64_t, SourceReference> locations;

    SLANG_EXPORT nonstd::expected<SourceReference, std::string> getLocation(LocationId id) const;
};

SLANG_EXPORT nonstd::expected<EncodedSourceGraph, std::string> encodeSourceGraph(
    const SourceGraph& graph, std::span<const SourceReference> extraLocations = {},
    const SourceGraphLimits& limits = {});

// Decode the source component of a record image. This is not a full unit reader
// and does not establish AST, compatibility or RegisteredUnit validity.
SLANG_EXPORT nonstd::expected<DecodedSourceGraph, std::string> decodeSourceGraph(
    std::span<const byte> bytes, const ContainerLimits& containerLimits = {},
    const SourceGraphLimits& graphLimits = {});

SLANG_EXPORT nonstd::expected<DecodedSourceGraph, std::string> decodeSourceGraph(
    const RecordTableView& view, const SourceGraphLimits& graphLimits = {});

} // namespace slang::serialization::detail
