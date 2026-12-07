// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ValueGraph.h"

#include "BinaryIO.h"

#include "slang/serialization/CompiledUnitFormat.h"

namespace slang::serialization::detail {
namespace {
struct Node {
    size_t record;
    RecordKind kind;
    ConstantPayload payload;
    std::string_view text;
    uint64_t expanded = 1;
    uint64_t bytes = sizeof(ConstantValue);
    size_t depth = 1;
    uint8_t state = 0;
};

bool add(uint64_t& value, uint64_t count, uint64_t limit) {
    if (value > limit || count > limit - value)
        return false;
    value += count;
    return true;
}
} // namespace

nonstd::expected<DecodedValueGraph, std::string> decodeValueGraph(const RecordTableView& view,
                                                                  const ValueGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto records = view.getRecords();
    size_t count = 0;
    for (auto& record : records) {
        if (record.domain == RecordDomain::Value)
            count++;
    }
    // Include identity-table capacity and traversal storage in the graph budget.
    constexpr size_t descriptorBytes = sizeof(Node) + 4 * sizeof(std::pair<uint64_t, size_t>) +
                                       3 * sizeof(size_t);
    if (count > limits.maxValues || count > limits.maxBytes / descriptorBytes)
        return fail("value graph descriptor limit exceeded");
    std::vector<Node> nodes;
    nodes.reserve(count);
    DecodedValueGraph result;
    result.ids.reserve(count);
    uint64_t edges = 0;
    uint64_t graphBytes = count * descriptorBytes;
    uint64_t scratchBytes = 0;
    for (size_t i = 0; i < records.size(); i++) {
        auto& record = records[i];
        if (record.domain != RecordDomain::Value)
            continue;
        Node node{};
        node.record = i;
        node.kind = RecordKind(record.kind);
        auto bytes = view.getPayload(i);
        if (node.kind == RecordKind::IntegerValue) {
            if (validateIntegerPayload(bytes, limits.maxIntegerBits) != IntegerDecodeError::None)
                return fail("invalid value integer or width limit");
            BinaryReader reader(bytes);
            uint64_t width;
            if (!reader.read(width, 4))
                return fail("truncated value integer");
            // Include integer planes and the digit scratch space used by the decoder.
            if (!add(node.bytes, width + ((width + 63) / 64) * 16, limits.maxBytes))
                return fail("integer value storage limit exceeded");
        }
        else if (node.kind == RecordKind::ConstantValue) {
            auto payload = decodeConstantPayload(bytes, std::min(limits.maxEdges - edges,
                                                                 (limits.maxBytes - graphBytes) /
                                                                     sizeof(ValueId)));
            if (!payload)
                return fail(payload.error());
            edges += payload->children.size();
            graphBytes += payload->children.size() * sizeof(ValueId);
            if (payload->children.size() >
                limits.maxBytes / (sizeof(ConstantValue) + sizeof(ValueId)))
                return fail("constant value scratch limit exceeded");
            scratchBytes = std::max(scratchBytes, payload->children.size() *
                                                      (sizeof(ConstantValue) + sizeof(ValueId)));
            node.payload = std::move(*payload);
            if (node.payload.kind == ConstantKind::String) {
                auto string = view.find(RecordDomain::String, node.payload.string.value);
                if (!string || records[*string].kind != uint32_t(RecordKind::StringBytes))
                    return fail("missing value string");
                BinaryReader reader(view.getPayload(*string));
                uint64_t size;
                std::span<const byte> text;
                if (!reader.read(size, 8) || !reader.readBytes(size, text) || reader.remaining())
                    return fail("invalid value string framing");
                node.text = {reinterpret_cast<const char*>(text.data()), text.size()};
                if (!add(node.bytes, size, limits.maxBytes) || !add(node.bytes, 1, limits.maxBytes))
                    return fail("value string storage limit exceeded");
            }
            // Conservative native container overhead, in addition to child values.
            uint64_t overhead = 0;
            switch (node.payload.kind) {
                case ConstantKind::Map:
                    overhead = sizeof(AssociativeArray) +
                               (node.payload.children.size() / 2) * 4 * sizeof(void*);
                    break;
                case ConstantKind::Queue:
                    overhead = sizeof(SVQueue) + 1024 +
                               node.payload.children.size() * sizeof(void*);
                    break;
                case ConstantKind::Union:
                    overhead = sizeof(SVUnion);
                    break;
                default:
                    break;
            }
            if (!add(node.bytes, overhead, limits.maxBytes))
                return fail("value container storage limit exceeded");
        }
        else {
            return fail("unsupported value record kind");
        }
        result.ids.emplace(record.id, nodes.size());
        nodes.push_back(std::move(node));
    }
    // Resolve every edge before native construction, including orphan subgraphs.
    for (auto& node : nodes) {
        for (auto child : node.payload.children) {
            if (!result.ids.contains(child.value))
                return fail("missing constant child value");
        }
    }
    struct Work {
        size_t index;
        size_t nextChild;
    };
    std::vector<Work> work;
    std::vector<size_t> order;
    uint64_t totalValues = 0, totalBytes = 0;
    for (size_t root = 0; root < nodes.size(); root++) {
        if (nodes[root].state)
            continue;
        nodes[root].state = 1;
        work.push_back({root, 0});
        while (!work.empty()) {
            auto& current = work.back();
            auto& node = nodes[current.index];
            if (work.size() > limits.maxDepth)
                return fail("constant value depth limit exceeded");
            if (current.nextChild < node.payload.children.size()) {
                auto child = result.ids.at(node.payload.children[current.nextChild].value);
                if (nodes[child].state == 1)
                    return fail("cyclic constant values");
                if (!nodes[child].state) {
                    nodes[child].state = 1;
                    work.push_back({child, 0});
                    continue;
                }
                current.nextChild++;
                auto& value = nodes[child];
                if (value.depth >= limits.maxDepth)
                    return fail("constant value depth limit exceeded");
                node.depth = std::max(node.depth, value.depth + 1);
                if (!add(node.expanded, value.expanded, limits.maxExpandedValues) ||
                    !add(node.bytes, value.bytes, limits.maxBytes))
                    return fail("constant value expansion limit exceeded");
            }
            else {
                if (!add(totalValues, node.expanded, limits.maxExpandedValues) ||
                    !add(totalBytes, node.bytes, limits.maxBytes))
                    return fail("total constant value expansion limit exceeded");
                node.state = 2;
                order.push_back(current.index);
                work.pop_back();
            }
        }
    }
    if (!add(totalBytes, graphBytes, limits.maxBytes) ||
        !add(totalBytes, scratchBytes, limits.maxBytes))
        return fail("combined constant value storage limit exceeded");
    result.values.resize(nodes.size());
    for (auto index : order) {
        auto& node = nodes[index];
        auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
            if (id != node.payload.string)
                return fail("unexpected constant string identity");
            return node.text;
        };
        auto child = [&](ValueId id) -> nonstd::expected<ConstantValue, std::string> {
            return result.values[result.ids.at(id.value)];
        };
        auto value = decodeConstantValue(node.kind, view.getPayload(node.record), string, child,
                                         limits.maxEdges, limits.maxBytes, limits.maxIntegerBits);
        if (!value)
            return fail(value.error());
        result.values[index] = std::move(*value);
    }
    return result;
}

} // namespace slang::serialization::detail
