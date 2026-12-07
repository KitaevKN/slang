// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DiagnosticRecords.h"

#include "RecordIO.h"
#include <bit>

namespace slang::serialization::detail {
namespace {
// This pass checks reference framing, not whether a builtin is registered. The
// owning decode validates against the trusted catalogue before publication.
bool readReference(BinaryReader& reader, Reference& ref, bool nullable) {
    return readReferenceShape(reader, ref, RecordDomain::Object, nullable);
}

struct WireNode {
    DiagnosticNode node;
    StringId code;
    // String arguments retain their positions without expanding the public Arg variant.
    std::vector<std::pair<size_t, StringId>> strings;
};
struct WireGraph {
    std::vector<WireNode> nodes;
    std::vector<uint64_t> roots;
};

bool readGraph(std::span<const byte> payload, WireGraph* output, const DiagnosticLimits& limits) {
    BinaryReader reader(payload);
    uint64_t count, budget = limits.maxEdges;
    if (!reader.read(count, 8) || count > limits.maxNodes || count > reader.remaining() / 72)
        return false;
    WireGraph graph;
    if (output)
        graph.nodes.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        WireNode entry;
        auto& node = entry.node;
        uint64_t phase, coalesce, args, ranges, notes;
        bool hasCoalesce;
        if (budget < 2 || !readId(reader, entry.code) || !reader.read(phase, 1) ||
            (phase != 1 && phase != 2) || !readBool(reader, hasCoalesce) || !reader.readZeros(6) ||
            !readId(reader, node.location, true) || !readReference(reader, node.symbol, true) ||
            !reader.read(coalesce, 8) || (!hasCoalesce && coalesce) || coalesce > SIZE_MAX)
            return false;
        budget -= 2;
        node.phase = DiagnosticPhase(phase);
        if (hasCoalesce)
            node.coalesceCount = coalesce;
        if (!readCount(reader, args, 24, budget))
            return false;
        if (output)
            node.args.reserve(size_t(args));
        for (uint64_t j = 0; j < args; j++) {
            uint64_t tag, value;
            if (!reader.read(tag, 1) || tag < 1 || tag > 6 || !reader.readZeros(7))
                return false;
            DiagnosticNode::Arg arg;
            if (tag == 6) {
                Reference ref;
                if (!readReference(reader, ref, false))
                    return false;
                arg = ref;
            }
            else {
                if (!reader.read(value, 8) || !reader.readZeros(8))
                    return false;
                switch (tag) {
                    case 1:
                        if (!value)
                            return false;
                        if (output)
                            entry.strings.emplace_back(size_t(j), StringId{value});
                        arg = std::string{};
                        break;
                    case 2:
                        arg = std::bit_cast<int64_t>(value);
                        break;
                    case 3:
                        arg = value;
                        break;
                    case 4:
                        if (value > UINT8_MAX)
                            return false;
                        arg = std::bit_cast<char>(uint8_t(value));
                        break;
                    case 5:
                        if (!value)
                            return false;
                        arg = ValueId{value};
                        break;
                }
            }
            if (output)
                node.args.push_back(std::move(arg));
        }
        if (!readCount(reader, ranges, 16, budget) || ranges > budget)
            return false;
        budget -= ranges;
        if (output)
            node.ranges.reserve(size_t(ranges));
        for (uint64_t j = 0; j < ranges; j++) {
            LocationId begin, end;
            if (!readId(reader, begin, true) || !readId(reader, end, true))
                return false;
            if (output)
                node.ranges.emplace_back(begin, end);
        }
        if (!readCount(reader, notes, 8, budget))
            return false;
        for (uint64_t j = 0; j < notes; j++) {
            uint64_t id;
            if (!reader.read(id, 8) || !id || id > count)
                return false;
            if (output)
                node.notes.push_back(id);
        }
        if (output)
            graph.nodes.push_back(std::move(entry));
    }
    uint64_t roots;
    if (!readCount(reader, roots, 8, budget))
        return false;
    for (uint64_t i = 0; i < roots; i++) {
        uint64_t id;
        if (!reader.read(id, 8) || !id || id > count)
            return false;
        if (output)
            graph.roots.push_back(id);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(graph);
    return true;
}
} // namespace

bool validateDiagnosticPayload(std::span<const byte> payload) {
    DiagnosticLimits limits;
    limits.maxNodes = UINT64_MAX;
    limits.maxEdges = UINT64_MAX;
    return readGraph(payload, nullptr, limits);
}

nonstd::expected<std::vector<byte>, std::string> encodeDiagnostics(
    const DiagnosticGraph& graph,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    std::span<const BuiltinReference> builtins, const DiagnosticLimits& limits) {
    auto valid = validateDiagnostics(graph, builtins, limits);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    std::vector<byte> bytes;
    auto string = [&](std::string_view str) {
        auto id = internString(str);
        if (!id || !id->value)
            return false;
        writeId(bytes, *id);
        return true;
    };
    auto reference = [&](const Reference& ref, bool nullable) {
        auto encoded = encodeReference(ref, RecordDomain::Object, nullable, builtins);
        SLANG_ASSERT(encoded);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    };
    appendInteger(bytes, graph.nodes.size(), 8);
    for (auto& node : graph.nodes) {
        if (!string(node.code))
            return nonstd::make_unexpected("cannot intern diagnostic code"s);
        appendInteger(bytes, uint8_t(node.phase), 1);
        appendInteger(bytes, node.coalesceCount.has_value(), 1);
        appendInteger(bytes, 0, 6);
        writeId(bytes, node.location);
        reference(node.symbol, true);
        appendInteger(bytes, node.coalesceCount.value_or(0), 8);
        appendInteger(bytes, node.args.size(), 8);
        for (auto& arg : node.args) {
            bool success = std::visit(
                [&](auto& value) {
                    using T = std::decay_t<decltype(value)>;
                    uint8_t tag;
                    if constexpr (std::is_same_v<T, std::string>)
                        tag = 1;
                    else if constexpr (std::is_same_v<T, int64_t>)
                        tag = 2;
                    else if constexpr (std::is_same_v<T, uint64_t>)
                        tag = 3;
                    else if constexpr (std::is_same_v<T, char>)
                        tag = 4;
                    else if constexpr (std::is_same_v<T, ValueId>)
                        tag = 5;
                    else
                        tag = 6;
                    appendInteger(bytes, tag, 1);
                    appendInteger(bytes, 0, 7);
                    if constexpr (std::is_same_v<T, Reference>) {
                        reference(value, false);
                    }
                    else {
                        if constexpr (std::is_same_v<T, std::string>) {
                            if (!string(value))
                                return false;
                        }
                        else if constexpr (std::is_same_v<T, ValueId>)
                            writeId(bytes, value);
                        else if constexpr (std::is_same_v<T, char>)
                            appendInteger(bytes, std::bit_cast<uint8_t>(value), 8);
                        else
                            appendInteger(bytes, uint64_t(value), 8);
                        appendInteger(bytes, 0, 8);
                    }
                    return true;
                },
                arg);
            if (!success)
                return nonstd::make_unexpected("cannot intern diagnostic argument"s);
        }
        appendInteger(bytes, node.ranges.size(), 8);
        for (auto [begin, end] : node.ranges) {
            writeId(bytes, begin);
            writeId(bytes, end);
        }
        appendInteger(bytes, node.notes.size(), 8);
        for (auto id : node.notes)
            appendInteger(bytes, id, 8);
    }
    appendInteger(bytes, graph.roots.size(), 8);
    for (auto id : graph.roots)
        appendInteger(bytes, id, 8);
    return bytes;
}

nonstd::expected<DiagnosticGraph, std::string> decodeDiagnostics(
    std::span<const byte> payload,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    std::span<const BuiltinReference> builtins, const DiagnosticLimits& limits) {
    WireGraph wire;
    if (!readGraph(payload, nullptr, limits) || !readGraph(payload, &wire, limits))
        return nonstd::make_unexpected("invalid diagnostic payload or limit"s);
    uint64_t budget = limits.maxTextBytes;
    auto string = [&](StringId id, std::string& dest) {
        auto value = resolveString(id);
        if (!value || value->size() > budget)
            return false;
        budget -= value->size();
        dest = *value;
        return true;
    };
    DiagnosticGraph graph;
    graph.roots = std::move(wire.roots);
    graph.nodes.reserve(wire.nodes.size());
    for (auto& entry : wire.nodes) {
        if (!string(entry.code, entry.node.code))
            return nonstd::make_unexpected("missing diagnostic code or text limit"s);
        for (auto [index, id] : entry.strings) {
            if (!string(id, std::get<std::string>(entry.node.args[index])))
                return nonstd::make_unexpected("missing diagnostic argument or text limit"s);
        }
        graph.nodes.push_back(std::move(entry.node));
    }
    auto valid = validateDiagnostics(graph, builtins, limits);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    return graph;
}

} // namespace slang::serialization::detail
