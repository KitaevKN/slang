// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ClassTypeGraph.h"

#include "ClassTypeRecords.h"
#include "SlcuRecordKind.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {

nonstd::expected<void, std::string> validateClassTypeLinks(
    const RecordTableView& view, std::span<const BuiltinReference> builtins, uint64_t maxNodes,
    uint64_t maxEntries, uint64_t maxDepth) {
    struct Node {
        std::vector<uint64_t> links;
        uint64_t depth = 1;
        uint8_t state = 0;
    };
    std::vector<Node> nodes;
    flat_hash_map<uint64_t, size_t> indices;
    auto records = view.getRecords();
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].kind != uint32_t(RecordKind::ClassType))
            continue;
        if (nodes.size() >= maxNodes)
            return nonstd::make_unexpected("class graph node limit exceeded"s);
        auto value = decodeClassTypePayload(view.getPayload(i), builtins, maxEntries);
        if (!value)
            return nonstd::make_unexpected(value.error());
        maxEntries -= value->common.attributes.size() + value->genericParameters.size() +
                      value->implementsIfaces.size() + value->declaredIfaces.size();
        if (value->canonical != localReference(ObjectId{records[i].id}))
            return nonstd::make_unexpected("class canonical reference must designate itself"s);
        Node node;
        if (value->baseClass.tag == ReferenceTag::Local)
            node.links.push_back(value->baseClass.value);
        for (auto list : {&value->implementsIfaces, &value->declaredIfaces})
            for (auto ref : *list)
                if (ref.tag == ReferenceTag::Local)
                    node.links.push_back(ref.value);
        indices.emplace(records[i].id, nodes.size());
        nodes.push_back(std::move(node));
    }
    for (auto& node : nodes) {
        for (auto& link : node.links) {
            auto target = indices.find(link);
            if (target == indices.end())
                return nonstd::make_unexpected("class inheritance target is not a class record"s);
            link = target->second;
        }
    }
    struct Frame {
        size_t node;
        size_t next = 0;
    };
    std::vector<Frame> path;
    for (size_t start = 0; start < nodes.size(); start++) {
        if (nodes[start].state == 2)
            continue;
        nodes[start].state = 1;
        path.push_back({start});
        while (!path.empty()) {
            if (path.size() > maxDepth)
                return nonstd::make_unexpected("class inheritance depth limit exceeded"s);
            auto& frame = path.back();
            auto& node = nodes[frame.node];
            if (frame.next != node.links.size()) {
                auto child = size_t(node.links[frame.next]);
                if (nodes[child].state == 1)
                    return nonstd::make_unexpected("cycle in class inheritance"s);
                if (nodes[child].state == 0) {
                    nodes[child].state = 1;
                    path.push_back({child});
                    continue;
                }
                if (nodes[child].depth >= maxDepth)
                    return nonstd::make_unexpected("class inheritance depth limit exceeded"s);
                node.depth = std::max(node.depth, nodes[child].depth + 1);
                frame.next++;
            }
            else {
                node.state = 2;
                path.pop_back();
            }
        }
    }
    return {};
}

} // namespace slang::serialization::detail
