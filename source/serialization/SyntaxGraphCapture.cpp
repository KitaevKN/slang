// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxGraph.h"
#include "SyntaxValueCodec.h"
#include "TokenValueCodec.h"

namespace slang::serialization::detail {
using namespace parsing;

namespace {
uint8_t tokenFlags(Token token) {
    switch (token.kind) {
        case TokenKind::IntegerBase:
        case TokenKind::RealLiteral:
        case TokenKind::TimeLiteral:
            return token.numericFlags().raw;
        default:
            return 0;
    }
}
struct TokenKey {
    Token token;
    bool operator==(const TokenKey& other) const {
        return token == other.token && token.isMissing() == other.token.isMissing() &&
               tokenFlags(token) == tokenFlags(other.token);
    }
};
struct TokenHash {
    size_t operator()(const TokenKey& key) const {
        size_t hash = 0;
        hash_combine(hash, key.token.kind);
        hash_combine(hash, key.token.location());
        hash_combine(hash, key.token.isMissing());
        hash_combine(hash, tokenFlags(key.token));
        return hash;
    }
};
} // namespace

nonstd::expected<SyntaxGraph, std::string> captureSyntaxGraph(
    const SourceManager& manager, std::span<const syntax::SyntaxNode* const> roots,
    std::span<const BufferID> sourceRoots, const SyntaxGraphLimits& limits) {
    auto result = captureSyntaxGraph(manager, roots, sourceRoots, {}, {}, limits);
    if (!result)
        return nonstd::make_unexpected(result.error());
    return std::move(result->graph);
}

nonstd::expected<CapturedSyntaxGraph, std::string> captureSyntaxGraph(
    const SourceManager& manager, std::span<const syntax::SyntaxNode* const> roots,
    std::span<const BufferID> sourceRoots, std::span<const syntax::SyntaxNode* const> extraNodes,
    std::span<const Token> extraTokens, const SyntaxGraphLimits& limits,
    std::span<const SourceLocation> extraLocations) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    CapturedSyntaxGraph result;
    auto& graph = result.graph;
    auto& nodes = result.syntaxIds;
    flat_hash_map<TokenKey, TokenId, TokenHash> tokens;
    flat_hash_map<std::string, StringId> strings;
    flat_hash_map<SourceLocation, LocationId> locations;
    std::vector<SourceLocation> originalLocations;
    struct Work {
        SyntaxElement id;
        std::variant<const syntax::SyntaxNode*, Token, Trivia> object;
    };
    std::vector<Work> work;
    uint64_t objects = limits.maxObjects, edges = limits.maxEdges, bytes = limits.maxBytes;
    auto consume = [](uint64_t& budget, uint64_t count) {
        if (count > budget)
            return false;
        budget -= count;
        return true;
    };
    auto nodeId = [&](const syntax::SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        if (auto it = nodes.find(&node); it != nodes.end())
            return it->second;
        if (!consume(objects, 1))
            return fail("syntax object limit exceeded");
        SyntaxId id{graph.syntax.size() + 1};
        graph.syntax.emplace_back();
        nodes.emplace(&node, id);
        work.push_back({{RecordDomain::Syntax, id.value}, &node});
        return id;
    };
    auto tokenId = [&](Token token) -> nonstd::expected<TokenId, std::string> {
        TokenKey key{token};
        if (auto it = tokens.find(key); it != tokens.end())
            return it->second;
        if (!consume(objects, 1))
            return fail("token object limit exceeded");
        TokenId id{graph.tokens.size() + 1};
        graph.tokens.emplace_back();
        tokens.emplace(key, id);
        work.push_back({{RecordDomain::Token, id.value}, token});
        return id;
    };
    auto stringId = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
        if (auto it = strings.find(std::string(text)); it != strings.end())
            return it->second;
        if (!consume(objects, 1) || !consume(bytes, text.size()))
            return fail("syntax string limit exceeded");
        StringId id{graph.strings.size() + 1};
        graph.strings.emplace_back(text);
        strings.emplace(graph.strings.back(), id);
        return id;
    };
    auto integerId = [&](const SVInt& integer) -> nonstd::expected<ValueId, std::string> {
        uint64_t size = ((uint64_t(integer.getBitWidth()) + 63) / 64) * 16;
        if (!consume(objects, 1) || !consume(bytes, size))
            return fail("syntax integer limit exceeded");
        graph.integers.push_back(integer);
        return ValueId{graph.integers.size()};
    };
    auto locationId = [&](SourceLocation location) -> nonstd::expected<LocationId, std::string> {
        if (location == SourceLocation{})
            return LocationId{};
        if (auto it = locations.find(location); it != locations.end())
            return it->second;
        if (!consume(objects, 1))
            return fail("syntax location limit exceeded");
        LocationId id{originalLocations.size() + 1};
        originalLocations.push_back(location);
        locations.emplace(location, id);
        return id;
    };
    if (!consume(edges, extraLocations.size()))
        return fail("extra syntax location limit exceeded");
    for (auto location : extraLocations) {
        auto id = locationId(location);
        if (!id)
            return fail(id.error());
        result.extraLocations.push_back(*id);
    }
    if (!consume(edges, roots.size()))
        return fail("syntax root limit exceeded");
    for (auto root : roots) {
        if (!root)
            return fail("null syntax root");
        auto id = nodeId(*root);
        if (!id)
            return fail(id.error());
        graph.roots.push_back(*id);
    }
    if (!consume(edges, extraNodes.size()) || !consume(edges, extraTokens.size()))
        return fail("syntax metadata edge limit exceeded");
    for (auto node : extraNodes) {
        if (!node)
            return fail("null syntax metadata reference");
        auto id = nodeId(*node);
        if (!id)
            return fail(id.error());
    }
    for (auto token : extraTokens) {
        auto id = tokenId(token);
        if (!id)
            return fail(id.error());
        result.extraTokens.push_back(*id);
    }
    for (size_t i = 0; i < work.size(); i++) {
        auto current = work[i]; // Interning can grow work; do not retain its references.
        if (current.id.domain == RecordDomain::Syntax) {
            auto node = std::get<const syntax::SyntaxNode*>(current.object);
            if (!consume(edges, node->getChildCount()))
                return fail("syntax edge limit exceeded");
            auto snapshot = captureSyntax(*node);
            if (!snapshot)
                return fail(snapshot.error());
            auto value = encodeSyntaxValue(*snapshot, nodeId, tokenId);
            if (!value)
                return fail(value.error());
            graph.syntax[size_t(current.id.id - 1)] = std::move(*value);
        }
        else if (current.id.domain == RecordDomain::Token) {
            auto token = std::get<Token>(current.object);
            if (token.rawText().size() > bytes)
                return fail("token text limit exceeded");
            if (token.kind == TokenKind::StringLiteral && token.valueText().size() > bytes)
                return fail("token string value limit exceeded");
            if (token.kind == TokenKind::IntegerLiteral &&
                ((uint64_t(token.intValue().getBitWidth()) + 63) / 64) * 16 > bytes)
                return fail("token integer value limit exceeded");
            auto snapshot = TokenSnapshotAccess::capture(token);
            auto location = snapshot.valid ? locationId(token.location()) : LocationId{};
            if (!location)
                return fail(location.error());
            auto view = token.trivia();
            if (!consume(edges, view.size()))
                return fail("trivia edge limit exceeded");
            std::vector<TriviaId> ids;
            for (auto trivia : view) {
                if (!consume(objects, 1))
                    return fail("trivia object limit exceeded");
                TriviaId id{graph.trivia.size() + 1};
                graph.trivia.emplace_back();
                work.push_back({{RecordDomain::Trivia, id.value}, trivia});
                ids.push_back(id);
            }
            auto value = encodeTokenValue(snapshot, *location, ids, stringId, integerId);
            if (!value)
                return fail(value.error());
            graph.tokens[size_t(current.id.id - 1)] = std::move(*value);
        }
        else {
            auto trivia = std::get<Trivia>(current.object);
            if (trivia.getRawText().size() > bytes)
                return fail("trivia text limit exceeded");
            auto snapshot = TokenSnapshotAccess::captureTrivia(trivia);
            LocationId location;
            SyntaxId syntax;
            std::vector<TokenId> ids;
            if (snapshot.hasExplicitLocation) {
                auto id = locationId(*trivia.getExplicitLocation());
                if (!id)
                    return fail(id.error());
                location = *id;
            }
            if (auto node = trivia.syntax()) {
                auto id = nodeId(*node);
                if (!id)
                    return fail(id.error());
                syntax = *id;
            }
            auto skipped = trivia.getSkippedTokens();
            if (!consume(edges, skipped.size()))
                return fail("skipped token limit exceeded");
            for (auto token : skipped) {
                auto id = tokenId(token);
                if (!id)
                    return fail(id.error());
                ids.push_back(*id);
            }
            auto value = encodeTriviaValue(snapshot, location, syntax, ids, stringId);
            if (!value)
                return fail(value.error());
            graph.trivia[size_t(current.id.id - 1)] = std::move(*value);
        }
    }
    std::vector<BufferID> buffers(sourceRoots.begin(), sourceRoots.end());
    flat_hash_set<BufferID> seen(buffers.begin(), buffers.end());
    for (auto location : originalLocations) {
        if (location != SourceLocation::NoLocation && location.valid() &&
            seen.insert(location.buffer()).second)
            buffers.push_back(location.buffer());
    }
    auto sources = captureSourceGraph(manager, buffers, limits.source);
    if (!sources)
        return fail(sources.error());
    for (auto location : originalLocations) {
        auto reference = sources->getLocation(location);
        if (!reference)
            return fail(reference.error());
        graph.locations.push_back(*reference);
    }
    sources->graph.roots.resize(sourceRoots.size());
    graph.sources = std::move(sources->graph);
    result.sourceIds = std::move(sources->sourceIds);
    auto valid = validateSyntaxGraph(graph, limits);
    if (!valid)
        return fail(valid.error());
    return result;
}
} // namespace slang::serialization::detail
