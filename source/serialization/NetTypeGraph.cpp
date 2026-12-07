// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "NetTypeGraph.h"

#include "LinkedListGraph.h"
#include "NetTypeRecords.h"
#include "SlcuRecordKind.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {

nonstd::expected<void, std::string> validateNetTypeAliases(
    const RecordTableView& view, std::span<const BuiltinReference> builtins, uint64_t maxNodes,
    uint64_t maxAttributes, uint64_t maxDepth) {
    struct Node {
        Reference target;
        size_t next = SIZE_MAX;
    };
    std::vector<Node> nodes;
    flat_hash_map<uint64_t, size_t> indices;
    auto records = view.getRecords();
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].kind != uint32_t(RecordKind::NetType))
            continue;
        if (nodes.size() >= maxNodes)
            return nonstd::make_unexpected("net type alias node limit exceeded"s);
        auto value = decodeNetTypePayload(view.getPayload(i), builtins, maxAttributes);
        if (!value)
            return nonstd::make_unexpected(value.error());
        maxAttributes -= value->common.attributes.size();
        indices.emplace(records[i].id, nodes.size());
        nodes.push_back({value->aliasTarget});
    }
    for (auto& node : nodes) {
        if (node.target.tag != ReferenceTag::Local)
            continue;
        auto target = indices.find(node.target.value);
        if (target == indices.end())
            return nonstd::make_unexpected("net type alias target is not a NetType record"s);
        node.next = target->second;
    }
    std::vector<size_t> successors;
    successors.reserve(nodes.size());
    for (auto& node : nodes)
        successors.push_back(node.next);
    return validateLinkedListGraph(successors, maxDepth, "net type alias");
}

} // namespace slang::serialization::detail
