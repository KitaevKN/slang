// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxGraph.h"

#include "SlcuWireEnums.h"
#include "SyntaxValueCodec.h"
#include "TokenValueCodec.h"

namespace slang::serialization::detail {
namespace {
nonstd::expected<std::string_view, std::string> getString(const SyntaxGraph& graph, StringId id) {
    if (!id.value || id.value > graph.strings.size())
        return nonstd::make_unexpected("missing graph string"s);
    return graph.strings[size_t(id.value - 1)];
}
nonstd::expected<SVInt, std::string> getInteger(const SyntaxGraph& graph, ValueId id) {
    if (!id.value || id.value > graph.integers.size())
        return nonstd::make_unexpected("missing graph integer"s);
    return graph.integers[size_t(id.value - 1)];
}

nonstd::expected<std::vector<SyntaxElement>, std::string> validateGraph(
    const SyntaxGraph& graph, const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto consume = [](uint64_t& budget, uint64_t count) {
        if (count > budget)
            return false;
        budget -= count;
        return true;
    };
    uint64_t objects = limits.maxObjects, bytes = limits.maxBytes, edges = limits.maxEdges;
    for (auto count : {graph.syntax.size(), graph.tokens.size(), graph.trivia.size(),
                       graph.locations.size(), graph.strings.size(), graph.integers.size()}) {
        if (!consume(objects, count))
            return fail("syntax graph object limit exceeded");
    }
    auto arrayBytes = [&](size_t count, size_t stride) {
        if (count > bytes / stride)
            return false;
        bytes -= count * stride;
        return true;
    };
    if (!arrayBytes(graph.syntax.size(), sizeof(SyntaxPayload)) ||
        !arrayBytes(graph.tokens.size(), sizeof(TokenPayload)) ||
        !arrayBytes(graph.trivia.size(), sizeof(TriviaPayload)) ||
        !arrayBytes(graph.locations.size(), sizeof(SourceReference)) ||
        !arrayBytes(graph.strings.size(), sizeof(std::string)) ||
        !arrayBytes(graph.integers.size(), sizeof(SVInt)) ||
        !arrayBytes(graph.roots.size(), sizeof(SyntaxId)))
        return fail("syntax graph storage limit exceeded");
    for (auto& integer : graph.integers) {
        if (!consume(bytes, ((uint64_t(integer.getBitWidth()) + 63) / 64) * 16))
            return fail("syntax graph value storage limit exceeded");
    }
    std::vector<uint64_t> locationLimits;
    auto sources = validateSourceGraph(graph.sources, limits.source, &locationLimits);
    if (!sources)
        return fail(sources.error());
    auto locationValid = [&](LocationId id) {
        if (!id.value)
            return true;
        if (id.value > graph.locations.size())
            return false;
        auto value = graph.locations[size_t(id.value - 1)];
        if (value.source == UINT64_MAX)
            return value.offset == 0;
        return value.source && value.source < locationLimits.size() &&
               value.offset <= locationLimits[size_t(value.source)];
    };
    for (size_t i = 0; i < graph.locations.size(); i++) {
        if (!locationValid(LocationId{i + 1}))
            return fail("invalid graph source location");
    }
    auto extentValid = [&](LocationId id, size_t length) {
        if (!id.value)
            return true;
        auto loc = graph.locations[size_t(id.value - 1)];
        if (loc.source == UINT64_MAX)
            return true;
        if (length > SourceLocation::NoLocation.offset() - loc.offset)
            return false;
        if (auto file = std::get_if<FileSourceRecord>(
                &graph.sources.sources[size_t(loc.source - 1)]))
            return loc.offset <= file->snapshot.originalBytes.size() &&
                   length <= file->snapshot.originalBytes.size() - loc.offset;
        return true; // Macro offsets can exceed the spelling length of their invocation.
    };
    for (auto& text : graph.strings) {
        if (!consume(bytes, text.size()))
            return fail("syntax graph string limit exceeded");
    }
    const size_t tokenOffset = graph.syntax.size();
    const size_t triviaOffset = tokenOffset + graph.tokens.size();
    const size_t count = triviaOffset + graph.trivia.size();
    if (count > bytes / sizeof(std::vector<size_t>))
        return fail("syntax graph allocation limit exceeded");
    bytes -= count * sizeof(std::vector<size_t>);
    std::vector<std::vector<size_t>> dependencies(count);
    auto index = [&](SyntaxElement element) -> std::optional<size_t> {
        if (!element.id)
            return {};
        switch (element.domain) {
            case RecordDomain::Syntax:
                if (element.id <= graph.syntax.size())
                    return size_t(element.id - 1);
                break;
            case RecordDomain::Token:
                if (element.id <= graph.tokens.size())
                    return tokenOffset + size_t(element.id - 1);
                break;
            case RecordDomain::Trivia:
                if (element.id <= graph.trivia.size())
                    return triviaOffset + size_t(element.id - 1);
                break;
            default:
                break;
        }
        return {};
    };
    auto addEdge = [&](size_t from, SyntaxElement to) {
        auto target = index(to);
        if (!target || !consume(edges, 1) || !consume(bytes, sizeof(size_t)))
            return false;
        dependencies[from].push_back(*target);
        return true;
    };
    std::vector<uint64_t> parents(graph.syntax.size());
    for (size_t i = 0; i < graph.syntax.size(); i++) {
        auto& node = graph.syntax[i];
        if (!validateSyntaxFields(node))
            return fail("invalid graph syntax fields");
        if (!arrayBytes(node.fields.size(), sizeof(std::vector<SyntaxElement>)))
            return fail("syntax field storage limit exceeded");
        auto descriptors = *getSyntaxFields(*WireEnum<syntax::SyntaxKind>::decode(node.kind));
        for (size_t f = 0; f < node.fields.size(); f++) {
            if (!arrayBytes(node.fields[f].size(), sizeof(SyntaxElement)))
                return fail("syntax element storage limit exceeded");
            for (auto child : node.fields[f]) {
                if (!addEdge(i, child))
                    return fail("invalid or excessive syntax dependency");
                if (child.domain == RecordDomain::Syntax) {
                    auto& target = graph.syntax[size_t(child.id - 1)];
                    auto kind = WireEnum<syntax::SyntaxKind>::decode(target.kind);
                    if (!kind || !descriptors[f].acceptsNode(*kind))
                        return fail("wrong graph syntax child type");
                    auto& parent = parents[size_t(child.id - 1)];
                    if (parent && parent != i + 1)
                        return fail("syntax child has conflicting parents");
                    parent = i + 1;
                    if (target.containsEnum && !node.containsEnum)
                        return fail("inconsistent syntax enum flag");
                }
            }
        }
    }
    for (size_t i = 0; i < graph.syntax.size(); i++) {
        if (graph.syntax[i].parent.value != parents[i])
            return fail("inconsistent syntax parent reference");
    }
    auto string = [&](StringId id) { return getString(graph, id); };
    auto integer = [&](ValueId id) { return getInteger(graph, id); };
    for (size_t i = 0; i < graph.tokens.size(); i++) {
        auto& token = graph.tokens[i];
        if (!validateTokenFields(token) || !locationValid(token.location) ||
            token.trivia.size() > UINT32_MAX)
            return fail("invalid graph token metadata");
        if (!arrayBytes(token.trivia.size(), sizeof(TriviaId)))
            return fail("token trivia storage limit exceeded");
        for (auto id : {token.rawText, token.stringValue}) {
            if (id.value) {
                auto text = string(id);
                if (!text || !consume(bytes, text->size()))
                    return fail("invalid or excessive graph token text");
            }
        }
        if (token.integerValue.value) {
            if (token.integerValue.value > graph.integers.size())
                return fail("missing graph integer");
            auto& value = graph.integers[size_t(token.integerValue.value - 1)];
            if (!consume(bytes, ((uint64_t(value.getBitWidth()) + 63) / 64) * 16))
                return fail("graph integer allocation limit exceeded");
        }
        auto snapshot = decodeTokenValue(token, string, integer, limits.maxBytes);
        if (!snapshot)
            return fail(snapshot.error());
        if (!snapshot->missing && !extentValid(token.location, snapshot->rawText.size()))
            return fail("token spelling exceeds its source extent");
        for (auto id : token.trivia) {
            if (!addEdge(tokenOffset + i, {RecordDomain::Trivia, id.value}))
                return fail("invalid or excessive token trivia dependency");
        }
    }
    for (size_t i = 0; i < graph.trivia.size(); i++) {
        auto& trivia = graph.trivia[i];
        if (!validateTriviaFields(trivia) || !locationValid(trivia.location) ||
            trivia.tokens.size() > UINT32_MAX)
            return fail("invalid graph trivia metadata");
        if (!arrayBytes(trivia.tokens.size(), sizeof(TokenId)))
            return fail("skipped token storage limit exceeded");
        if (trivia.rawText.value) {
            auto text = string(trivia.rawText);
            if (!text || text->size() > UINT32_MAX || !consume(bytes, text->size()))
                return fail("invalid or excessive graph trivia text");
            if (!extentValid(trivia.location, text->size()))
                return fail("trivia text exceeds its source extent");
            if (trivia.location.value) {
                auto loc = graph.locations[size_t(trivia.location.value - 1)];
                auto offset = loc.source == UINT64_MAX ? SourceLocation::NoLocation.offset()
                                                       : loc.offset;
                if (text->size() > SourceLocation::NoLocation.offset() - offset)
                    return fail("trivia location range is not representable");
            }
        }
        if (trivia.syntax.value &&
            !addEdge(triviaOffset + i, {RecordDomain::Syntax, trivia.syntax.value}))
            return fail("invalid trivia syntax dependency");
        for (auto id : trivia.tokens) {
            if (!addEdge(triviaOffset + i, {RecordDomain::Token, id.value}))
                return fail("invalid or excessive skipped token dependency");
        }
    }
    if (!consume(edges, graph.roots.size()))
        return fail("syntax root limit exceeded");
    for (auto id : graph.roots) {
        auto root = index({RecordDomain::Syntax, id.value});
        if (!root || graph.syntax[*root].parent.value)
            return fail("invalid syntax root");
    }
    std::vector<uint8_t> colors(count);
    std::vector<size_t> depths(count, 1);
    struct Frame {
        size_t node;
        size_t next;
    };
    std::vector<Frame> stack;
    std::vector<SyntaxElement> order;
    for (size_t start = 0; start < count; start++) {
        if (colors[start])
            continue;
        colors[start] = 1;
        stack.push_back({start, 0});
        while (!stack.empty()) {
            auto& frame = stack.back();
            auto node = frame.node;
            if (frame.next < dependencies[node].size()) {
                auto child = dependencies[node][frame.next++];
                if (colors[child] == 1)
                    return fail("cyclic syntax/token/trivia dependencies");
                if (!colors[child]) {
                    if (stack.size() >= limits.maxDepth)
                        return fail("syntax graph depth limit exceeded");
                    colors[child] = 1;
                    stack.push_back({child, 0});
                }
                continue;
            }
            for (auto child : dependencies[node])
                depths[node] = std::max(depths[node], depths[child] + 1);
            if (depths[node] > limits.maxDepth)
                return fail("syntax graph depth limit exceeded");
            colors[node] = 2;
            order.push_back(node < tokenOffset ? SyntaxElement{RecordDomain::Syntax, node + 1}
                            : node < triviaOffset
                                ? SyntaxElement{RecordDomain::Token, node - tokenOffset + 1}
                                : SyntaxElement{RecordDomain::Trivia, node - triviaOffset + 1});
            stack.pop_back();
        }
    }
    return order;
}
} // namespace

nonstd::expected<void, std::string> validateSyntaxGraph(const SyntaxGraph& graph,
                                                        const SyntaxGraphLimits& limits) {
    auto result = validateGraph(graph, limits);
    if (!result)
        return nonstd::make_unexpected(result.error());
    return {};
}

nonstd::expected<RestoredSyntaxGraph, std::string> restoreSyntaxGraph(
    SourceManager& manager, const SyntaxGraph& graph,
    std::span<const SourceLibrary* const> libraries, const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto order = validateGraph(graph, limits);
    if (!order)
        return fail(order.error());
    auto sources = restoreSourceGraph(manager, graph.sources, libraries, limits.source);
    if (!sources)
        return fail(sources.error());
    RestoredSyntaxGraph result;
    result.alloc = std::make_unique<BumpAllocator>();
    result.sources = std::move(*sources);
    result.syntax.resize(graph.syntax.size() + 1);
    result.tokens.resize(graph.tokens.size() + 1);
    result.trivia.resize(graph.trivia.size() + 1);
    auto string = [&](StringId id) { return getString(graph, id); };
    auto integer = [&](ValueId id) { return getInteger(graph, id); };
    auto location = [&](LocationId id) {
        return result.sources.getLocation(id.value ? graph.locations[size_t(id.value - 1)]
                                                   : SourceReference{});
    };
    for (auto item : *order) {
        size_t id = size_t(item.id);
        if (item.domain == RecordDomain::Syntax) {
            auto node = restoreSyntaxValue(
                *result.alloc, graph.syntax[id - 1],
                [&](SyntaxId ref) -> nonstd::expected<syntax::SyntaxNode*, std::string> {
                    return result.syntax[size_t(ref.value)];
                },
                [&](TokenId ref) -> nonstd::expected<parsing::Token, std::string> {
                    return result.tokens[size_t(ref.value)];
                });
            if (!node)
                return fail(node.error());
            result.syntax[id] = *node;
        }
        else if (item.domain == RecordDomain::Token) {
            auto& value = graph.tokens[id - 1];
            auto snapshot = decodeTokenValue(value, string, integer, limits.maxBytes);
            if (!snapshot)
                return fail(snapshot.error());
            auto loc = snapshot->valid ? location(value.location) : SourceLocation::NoLocation;
            if (!loc)
                return fail(loc.error());
            std::vector<parsing::Trivia> trivia;
            for (auto ref : value.trivia)
                trivia.push_back(result.trivia[size_t(ref.value)]);
            auto token = TokenSnapshotAccess::restore(*result.alloc, *snapshot, *loc, trivia);
            if (!token)
                return fail(token.error());
            result.tokens[id] = *token;
        }
        else {
            auto& value = graph.trivia[id - 1];
            auto snapshot = decodeTriviaValue(value, string, limits.maxBytes);
            if (!snapshot)
                return fail(snapshot.error());
            std::optional<SourceLocation> explicitLocation;
            if (value.location.value) {
                auto loc = location(value.location);
                if (!loc)
                    return fail(loc.error());
                explicitLocation = *loc;
            }
            std::vector<parsing::Token> tokens;
            for (auto ref : value.tokens)
                tokens.push_back(result.tokens[size_t(ref.value)]);
            auto trivia = TokenSnapshotAccess::restoreTrivia(
                *result.alloc, *snapshot, explicitLocation, tokens,
                value.syntax.value ? result.syntax[size_t(value.syntax.value)] : nullptr);
            if (!trivia)
                return fail(trivia.error());
            result.trivia[id] = *trivia;
        }
    }
    for (size_t i = 0; i < graph.syntax.size(); i++)
        result.syntax[i + 1]->parent = result.syntax[size_t(graph.syntax[i].parent.value)];
    for (auto root : graph.roots)
        result.roots.push_back(result.syntax[size_t(root.value)]);
    return result;
}
} // namespace slang::serialization::detail
