// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DiagnosticCodec.h"

#include "slang/ast/types/Type.h"
#include "slang/util/Hash.h"

namespace slang::serialization::detail {

std::optional<DiagCode> findDiagnosticCode(std::string_view name) {
    static const auto codes = [] {
        flat_hash_map<std::string_view, DiagCode> result;
        for (auto code : DiagCode::KnownCodes) {
            auto [it, inserted] = result.emplace(toString(code), code);
            SLANG_ASSERT(inserted);
        }
        return result;
    }();
    auto it = codes.find(name);
    if (it == codes.end())
        return std::nullopt;
    return it->second;
}

namespace {
nonstd::expected<std::vector<size_t>, std::string> validateGraph(
    const DiagnosticGraph& graph, std::span<const BuiltinReference> builtins,
    const DiagnosticLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (graph.nodes.size() > limits.maxNodes)
        return fail("diagnostic node limit exceeded");
    uint64_t edges = limits.maxEdges, bytes = limits.maxTextBytes;
    auto consume = [](uint64_t& budget, uint64_t count) {
        if (count > budget)
            return false;
        budget -= count;
        return true;
    };
    if (!consume(edges, graph.roots.size()))
        return fail("diagnostic root limit exceeded");
    std::vector<uint8_t> owned(graph.nodes.size());
    auto own = [&](uint64_t id) {
        if (!id || id > graph.nodes.size() || owned[size_t(id - 1)])
            return false;
        owned[size_t(id - 1)] = 1;
        return true;
    };
    for (auto root : graph.roots) {
        if (!own(root))
            return fail("invalid or shared diagnostic root");
    }
    for (auto& node : graph.nodes) {
        if (node.phase != DiagnosticPhase::Syntax && node.phase != DiagnosticPhase::RegisteredUnit)
            return fail("invalid diagnostic checkpoint phase");
        if (!consume(bytes, node.code.size()) || !findDiagnosticCode(node.code))
            return fail("unknown diagnostic code or text limit");
        if (!validateReference(node.symbol, RecordDomain::Object, true, builtins))
            return fail("invalid diagnostic symbol reference");
        if (node.coalesceCount && *node.coalesceCount > SIZE_MAX)
            return fail("diagnostic coalescing count is not representable");
        for (auto count : {size_t(2), node.args.size(), node.ranges.size(), node.ranges.size(),
                           node.notes.size()}) {
            if (!consume(edges, count))
                return fail("diagnostic edge limit exceeded");
        }
        for (auto& arg : node.args) {
            if (auto str = std::get_if<std::string>(&arg)) {
                if (!consume(bytes, str->size()))
                    return fail("diagnostic text limit exceeded");
            }
            else if (auto value = std::get_if<ValueId>(&arg)) {
                if (!value->value)
                    return fail("absent diagnostic value reference");
            }
            else if (auto type = std::get_if<Reference>(&arg)) {
                if (!validateReference(*type, RecordDomain::Object, false, builtins))
                    return fail("invalid diagnostic type reference");
            }
        }
        for (auto note : node.notes) {
            if (!own(note))
                return fail("invalid or shared diagnostic note");
        }
    }
    std::vector<size_t> order;
    struct Work {
        size_t index;
        size_t depth;
        bool finish;
    };
    std::vector<Work> work;
    for (auto root : graph.roots)
        work.push_back({size_t(root - 1), 1, false});
    while (!work.empty()) {
        auto item = work.back();
        work.pop_back();
        if (item.depth > limits.maxDepth)
            return fail("diagnostic note depth limit exceeded");
        if (item.finish) {
            order.push_back(item.index);
            continue;
        }
        // Every node has at most one owner; a reachable cycle would already have
        // duplicated a root or a note owner. Disconnected cycles are caught below.
        work.push_back({item.index, item.depth, true});
        for (auto note : graph.nodes[item.index].notes)
            work.push_back({size_t(note - 1), item.depth + 1, false});
    }
    if (order.size() != graph.nodes.size())
        return fail("unreachable diagnostic notes or cycle");
    return order;
}
} // namespace

nonstd::expected<void, std::string> validateDiagnostics(const DiagnosticGraph& graph,
                                                        std::span<const BuiltinReference> builtins,
                                                        const DiagnosticLimits& limits) {
    auto valid = validateGraph(graph, builtins, limits);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    return {};
}

nonstd::expected<DiagnosticGraph, std::string> captureDiagnostics(
    std::span<const Diagnostic> diagnostics, const DiagnosticCaptureContext& context,
    const DiagnosticLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    DiagnosticGraph result;
    struct Work {
        const Diagnostic* diagnostic;
        size_t depth;
    };
    std::vector<Work> work;
    if (diagnostics.size() > limits.maxNodes)
        return fail("diagnostic node limit exceeded");
    uint64_t edges = limits.maxEdges, bytes = limits.maxTextBytes;
    auto consume = [](uint64_t& budget, uint64_t count) {
        if (count > budget)
            return false;
        budget -= count;
        return true;
    };
    if (!consume(edges, diagnostics.size()))
        return fail("diagnostic root limit exceeded");
    for (auto& diagnostic : diagnostics) {
        work.push_back({&diagnostic, 1});
        result.roots.push_back(work.size());
    }
    auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
        if (value == SourceLocation{})
            return LocationId{};
        auto id = context.location(value);
        if (!id || !id->value)
            return fail(id ? "missing diagnostic location identity" : id.error());
        return *id;
    };
    for (size_t i = 0; i < work.size(); i++) {
        auto [input, depth] = work[i];
        if (depth > limits.maxDepth || input->notes.size() > limits.maxNodes - work.size())
            return fail("diagnostic node or depth limit exceeded");
        for (auto count : {size_t(2), input->args.size(), input->ranges.size(),
                           input->ranges.size(), input->notes.size()}) {
            if (!consume(edges, count))
                return fail("diagnostic edge limit exceeded");
        }
        if (!consume(bytes, toString(input->code).size()))
            return fail("diagnostic text limit exceeded");
        for (auto& arg : input->args) {
            if (auto str = std::get_if<std::string>(&arg); str && !consume(bytes, str->size()))
                return fail("diagnostic text limit exceeded");
        }
        DiagnosticNode node;
        node.phase = context.phase;
        node.code = toString(input->code);
        if (findDiagnosticCode(node.code) != input->code)
            return fail("unregistered diagnostic code");
        auto loc = location(input->location);
        if (!loc)
            return fail(loc.error());
        node.location = *loc;
        if (input->symbol) {
            auto symbol = context.symbol(*input->symbol);
            if (!symbol)
                return fail(symbol.error());
            node.symbol = *symbol;
            if (!validateReference(node.symbol, RecordDomain::Object, false, context.builtins))
                return fail("invalid captured diagnostic symbol");
        }
        for (auto& arg : input->args) {
            auto captured = std::visit(
                [&](auto& value) -> nonstd::expected<DiagnosticNode::Arg, std::string> {
                    using T = std::decay_t<decltype(value)>;
                    if constexpr (std::is_same_v<T, ConstantValue>) {
                        auto id = context.value(value);
                        if (!id)
                            return fail(id.error());
                        return DiagnosticNode::Arg(*id);
                    }
                    else if constexpr (std::is_same_v<T, Diagnostic::CustomArgType>) {
                        auto type = std::any_cast<const ast::Type*>(&value.second);
                        if (value.first != SLANG_TYPEOF(const ast::Type*) || !type || !*type)
                            return fail("unregistered diagnostic custom argument");
                        auto id = context.type(**type);
                        if (!id)
                            return fail(id.error());
                        return DiagnosticNode::Arg(*id);
                    }
                    else {
                        return DiagnosticNode::Arg(value);
                    }
                },
                arg);
            if (!captured)
                return fail(captured.error());
            node.args.push_back(std::move(*captured));
        }
        for (auto range : input->ranges) {
            auto start = location(range.start());
            auto end = location(range.end());
            if (!start || !end)
                return fail(!start ? start.error() : end.error());
            node.ranges.emplace_back(*start, *end);
        }
        for (auto& note : input->notes) {
            work.push_back({&note, depth + 1});
            node.notes.push_back(work.size());
        }
        if (input->coalesceCount)
            node.coalesceCount = *input->coalesceCount;
        result.nodes.push_back(std::move(node));
    }
    auto valid = validateDiagnostics(result, context.builtins, limits);
    if (!valid)
        return fail(valid.error());
    return result;
}

nonstd::expected<Diagnostics, std::string> restoreDiagnostics(
    const DiagnosticGraph& graph, const DiagnosticRestoreContext& context,
    const DiagnosticLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto order = validateGraph(graph, context.builtins, limits);
    if (!order)
        return fail(order.error());
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        return id.value ? context.location(id) : SourceLocation{};
    };
    std::vector<Diagnostic> nodes(graph.nodes.size());
    for (auto index : *order) {
        auto& value = graph.nodes[index];
        auto& node = nodes[index];
        node.code = *findDiagnosticCode(value.code);
        auto loc = location(value.location);
        if (!loc)
            return fail(loc.error());
        node.location = *loc;
        if (value.symbol.tag != ReferenceTag::Null) {
            auto symbol = context.symbol(value.symbol);
            if (!symbol || !*symbol)
                return fail(symbol ? "missing diagnostic symbol" : symbol.error());
            node.symbol = *symbol;
        }
        for (auto& arg : value.args) {
            auto restored = std::visit(
                [&](auto& input) -> nonstd::expected<Diagnostic::Arg, std::string> {
                    using T = std::decay_t<decltype(input)>;
                    if constexpr (std::is_same_v<T, ValueId>) {
                        auto value = context.value(input);
                        if (!value)
                            return fail(value.error());
                        return Diagnostic::Arg(std::move(*value));
                    }
                    else if constexpr (std::is_same_v<T, Reference>) {
                        auto type = context.type(input);
                        if (!type || !*type)
                            return fail(type ? "missing diagnostic type" : type.error());
                        return Diagnostic::Arg(
                            Diagnostic::CustomArgType{SLANG_TYPEOF(const ast::Type*), *type});
                    }
                    else {
                        return Diagnostic::Arg(input);
                    }
                },
                arg);
            if (!restored)
                return fail(restored.error());
            node.args.push_back(std::move(*restored));
        }
        for (auto& [beginId, endId] : value.ranges) {
            auto begin = location(beginId);
            auto end = location(endId);
            if (!begin || !end)
                return fail(!begin ? begin.error() : end.error());
            node.ranges.emplace_back(*begin, *end);
        }
        if (value.coalesceCount)
            node.coalesceCount = size_t(*value.coalesceCount);
        for (auto id : value.notes)
            node.notes.push_back(std::move(nodes[size_t(id - 1)]));
    }
    Diagnostics result;
    for (auto root : graph.roots)
        result.push_back(std::move(nodes[size_t(root - 1)]));
    return result;
}

} // namespace slang::serialization::detail
