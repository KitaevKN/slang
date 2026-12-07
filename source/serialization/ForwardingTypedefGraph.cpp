// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ForwardingTypedefGraph.h"

#include "ForwardingTypedefRecords.h"
#include "LinkedListGraph.h"
#include "SlcuRecordKind.h"
#include "TypeAliasRecords.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {

nonstd::expected<void, std::string> validateForwardingTypedefLinks(
    const RecordTableView& view, std::span<const BuiltinReference> builtins, uint64_t maxNodes,
    uint64_t maxEntries, uint64_t maxDepth) {
    struct Node {
        Reference link;
        size_t next = SIZE_MAX;
    };
    std::vector<Node> nodes;
    std::vector<Reference> heads;
    flat_hash_map<uint64_t, size_t> indices;
    auto records = view.getRecords();
    for (size_t i = 0; i < records.size(); i++) {
        auto kind = RecordKind(records[i].kind);
        if (kind != RecordKind::ForwardingTypedef && kind != RecordKind::TypeAlias)
            continue;
        if (!maxNodes)
            return nonstd::make_unexpected("forward typedef graph node limit exceeded"s);
        maxNodes--;
        if (kind == RecordKind::TypeAlias) {
            auto value = decodeTypeAliasPayload(view.getPayload(i), builtins, maxEntries);
            if (!value)
                return nonstd::make_unexpected(value.error());
            maxEntries -= value->common.attributes.size();
            heads.push_back(value->firstForward);
        }
        else {
            auto value = decodeForwardingTypedefPayload(view.getPayload(i), maxEntries);
            if (!value)
                return nonstd::make_unexpected(value.error());
            maxEntries -= value->common.attributes.size();
            indices.emplace(records[i].id, nodes.size());
            nodes.push_back({value->next});
        }
    }
    for (auto ref : heads) {
        if (ref.tag == ReferenceTag::Local && !indices.contains(ref.value))
            return nonstd::make_unexpected("type alias head is not a ForwardingTypedef record"s);
    }
    for (auto& node : nodes) {
        if (node.link.tag != ReferenceTag::Local)
            continue;
        auto target = indices.find(node.link.value);
        if (target == indices.end())
            return nonstd::make_unexpected("forward typedef successor has incorrect record kind"s);
        node.next = target->second;
    }
    std::vector<size_t> successors;
    successors.reserve(nodes.size());
    for (auto& node : nodes)
        successors.push_back(node.next);
    return validateLinkedListGraph(successors, maxDepth, "forward typedef");
}

} // namespace slang::serialization::detail
