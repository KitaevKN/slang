// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PatternVarGraph.h"

#include "LinkedListGraph.h"
#include "PatternVarRecords.h"
#include "SlcuRecordKind.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {

nonstd::expected<void, std::string> validatePatternVarLinks(
    const RecordTableView& view, std::span<const BuiltinReference> builtins,
    const SyntaxGraphLimits& limits) {
    flat_hash_map<uint64_t, size_t> indices;
    std::vector<Reference> links;
    uint64_t remaining = limits.maxEdges;
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        auto& record = view.getRecords()[i];
        if (RecordKind(record.kind) != RecordKind::PatternVar)
            continue;
        if (links.size() >= limits.maxObjects || view.getPayload(i).size() > limits.maxBytes)
            return nonstd::make_unexpected("pattern variable graph object or byte limit exceeded"s);
        auto payload = decodePatternVarPayload(view.getPayload(i), builtins, remaining);
        if (!payload)
            return nonstd::make_unexpected(payload.error());
        for (auto count : {payload->common.attributes.size(), payload->portBackrefs.size(),
                           size_t(payload->nextTemp.tag != ReferenceTag::Null)}) {
            if (count > remaining)
                return nonstd::make_unexpected("pattern variable graph edge limit exceeded"s);
            remaining -= count;
        }
        indices.emplace(record.id, links.size());
        links.push_back(payload->nextTemp);
    }
    std::vector<size_t> successors(links.size(), SIZE_MAX);
    for (size_t i = 0; i < links.size(); i++) {
        auto link = links[i];
        if (link.tag != ReferenceTag::Local)
            continue;
        auto next = indices.find(link.value);
        if (next == indices.end())
            return nonstd::make_unexpected(
                "temporary successor is not a supported temporary record"s);
        successors[i] = next->second;
    }
    return validateLinkedListGraph(successors, limits.maxDepth, "pattern variable");
}

} // namespace slang::serialization::detail
