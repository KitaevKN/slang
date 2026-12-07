// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "BinaryIO.h"
#include "SyntaxGraphCodec.h"

#include "slang/serialization/CompiledUnitFormat.h"

namespace slang::serialization::detail {

nonstd::expected<uint64_t, std::string> DecodedSyntaxGraph::getLocalId(RecordDomain domain,
                                                                       uint64_t wireId) const {
    if (domain == RecordDomain::None || size_t(domain) >= ids.size())
        return nonstd::make_unexpected("invalid graph reference domain"s);
    if (!wireId)
        return uint64_t(0);
    auto& map = ids[size_t(domain)];
    auto it = map.find(wireId);
    if (it == map.end())
        return nonstd::make_unexpected("missing graph reference"s);
    return it->second;
}

nonstd::expected<DecodedSyntaxGraph, std::string> decodeSyntaxGraph(
    std::span<const byte> bytes, std::span<const SyntaxId> roots,
    const ContainerLimits& containerLimits, const SyntaxGraphLimits& limits) {
    auto view = RecordTableView::read(bytes, containerLimits, limits.maxBytes);
    if (!view)
        return nonstd::make_unexpected(view.error());
    return decodeSyntaxGraph(*view, roots, limits);
}

nonstd::expected<DecodedSyntaxGraph, std::string> decodeSyntaxGraph(
    const RecordTableView& view, std::span<const SyntaxId> roots, const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto source = decodeSourceGraph(view, limits.source);
    if (!source)
        return fail(source.error());
    DecodedSyntaxGraph result;
    auto& graph = result.graph;
    graph.sources = std::move(source->graph);
    result.ids[size_t(RecordDomain::Source)] = std::move(source->sourceIds);
    result.ids[size_t(RecordDomain::Library)] = std::move(source->libraryIds);
    uint64_t objects = limits.maxObjects, bytes = limits.maxBytes;
    auto consume = [&](uint64_t amount) {
        if (amount > bytes)
            return false;
        bytes -= amount;
        return true;
    };
    auto records = view.getRecords();
    for (size_t i = 0; i < records.size(); i++) {
        auto& record = records[i];
        auto kind = RecordKind(record.kind);
        if (kind != RecordKind::StringBytes && kind != RecordKind::IntegerValue &&
            kind != RecordKind::SourceLocation && kind != RecordKind::SyntaxNode &&
            kind != RecordKind::Token && kind != RecordKind::Trivia)
            continue;
        if (!objects || !consume(128))
            return fail("syntax image object allocation limit exceeded");
        objects--;
        auto payload = view.getPayload(i);
        uint64_t localId = 0;
        if (kind == RecordKind::IntegerValue) {
            BinaryReader reader(payload);
            uint64_t width;
            if (!reader.read(width, 4) || !consume(width * 2 + sizeof(SVInt)))
                return fail("syntax image integer allocation limit exceeded");
            SVInt integer;
            if (decodeInteger(payload, integer, bitwidth_t(width)) != IntegerDecodeError::None)
                return fail("invalid syntax image integer");
            graph.integers.push_back(std::move(integer));
            localId = graph.integers.size();
        }
        else if (kind == RecordKind::SourceLocation) {
            auto it = source->locations.find(record.id);
            if (it == source->locations.end() || !consume(sizeof(SourceReference)))
                return fail("invalid syntax image location");
            graph.locations.push_back(it->second);
            localId = graph.locations.size();
        }
        else {
            // Conservatively cover native field-vector overhead as well as payload
            // bytes before invoking the individual bounded array decoders.
            if (payload.size() > bytes / 4)
                return fail("syntax image payload allocation limit exceeded");
            consume(payload.size() * 4);
            if (kind == RecordKind::StringBytes) {
                auto text = decodeString(payload);
                if (!text)
                    return fail(text.error());
                graph.strings.push_back(std::move(*text));
                localId = graph.strings.size();
            }
            else if (kind == RecordKind::SyntaxNode) {
                auto value = decodeSyntax(payload, limits.maxEdges);
                if (!value)
                    return fail(value.error());
                graph.syntax.push_back(std::move(*value));
                localId = graph.syntax.size();
            }
            else if (kind == RecordKind::Token) {
                auto value = decodeToken(payload, limits.maxEdges);
                if (!value)
                    return fail(value.error());
                graph.tokens.push_back(std::move(*value));
                localId = graph.tokens.size();
            }
            else {
                auto value = decodeTrivia(payload, limits.maxEdges);
                if (!value)
                    return fail(value.error());
                graph.trivia.push_back(std::move(*value));
                localId = graph.trivia.size();
            }
        }
        result.ids[size_t(record.domain)].emplace(record.id, localId);
    }
    auto remap = [&]<RecordDomain Domain>(LocalId<Domain>& id) {
        auto local = result.getLocalId(Domain, id.value);
        if (!local)
            return false;
        id.value = *local;
        return true;
    };
    for (auto& node : graph.syntax) {
        if (!remap(node.parent))
            return fail("missing syntax parent reference");
        for (auto& field : node.fields) {
            for (auto& element : field) {
                auto local = result.getLocalId(element.domain, element.id);
                if (!local)
                    return fail(local.error());
                element.id = *local;
            }
        }
    }
    for (auto& token : graph.tokens) {
        if (!remap(token.rawText) || !remap(token.stringValue) || !remap(token.integerValue) ||
            !remap(token.location))
            return fail("missing token value or location reference");
        for (auto& trivia : token.trivia) {
            if (!remap(trivia))
                return fail("missing token trivia reference");
        }
    }
    for (auto& trivia : graph.trivia) {
        if (!remap(trivia.rawText) || !remap(trivia.location) || !remap(trivia.syntax))
            return fail("missing trivia value or syntax reference");
        for (auto& token : trivia.tokens) {
            if (!remap(token))
                return fail("missing skipped token reference");
        }
    }
    if (roots.size() > limits.maxEdges || roots.size() > bytes / sizeof(SyntaxId))
        return fail("syntax image root limit exceeded");
    for (auto root : roots) {
        if (!remap(root))
            return fail("missing syntax root reference");
        graph.roots.push_back(root);
    }
    auto valid = validateSyntaxGraph(graph, limits);
    if (!valid)
        return fail(valid.error());
    return result;
}
} // namespace slang::serialization::detail
