// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ConstantValueCodec.h"

namespace slang::serialization::detail {

struct ValueGraphLimits {
    uint64_t maxValues = 1'000'000;
    uint64_t maxEdges = 8'000'000;
    // Counts expanded by-value copies across all retained native values.
    uint64_t maxExpandedValues = 8'000'000;
    uint64_t maxBytes = uint64_t(1) << 30;
    size_t maxDepth = 256;
    bitwidth_t maxIntegerBits = 1 << 20;
};

struct DecodedValueGraph {
    flat_hash_map<uint64_t, size_t> ids;
    std::vector<ConstantValue> values;

    const ConstantValue* find(ValueId id) const {
        auto it = ids.find(id.value);
        return it == ids.end() ? nullptr : &values[it->second];
    }
};

// Owns decoded storage, independent of the record image. All Value-domain records
// are checked, including disconnected values. Native allocation starts only after
// link, cycle, depth and expanded-copy budget validation of the whole graph.
SLANG_EXPORT nonstd::expected<DecodedValueGraph, std::string> decodeValueGraph(
    const RecordTableView& view, const ValueGraphLimits& limits = {});

} // namespace slang::serialization::detail
