// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxTreeCapture.h"

#include "RecordValueTable.h"
#include "SyntaxTreeGraph.h"

namespace slang::serialization::detail {

nonstd::expected<CapturedSyntaxTrees, std::string> captureSyntaxTrees(
    const SourceManager& manager, std::span<const SyntaxTreeCaptureInput> trees,
    std::span<const syntax::SyntaxNode* const> extraNodes,
    std::span<const SourceLocation> extraLocations,
    std::span<const SourceLibrary* const> extraLibraries, const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (trees.size() > limits.maxObjects || extraNodes.size() > limits.maxEdges ||
        extraLocations.size() > limits.maxEdges || extraLibraries.size() > limits.maxObjects)
        return fail("syntax tree collection limit exceeded");
    flat_hash_set<uint64_t> owners;
    flat_hash_set<const syntax::SyntaxTree*> nativeTrees;
    std::vector<const syntax::SyntaxNode*> roots, nodes;
    std::vector<parsing::Token> tokens;
    std::vector<BufferID> buffers;
    std::vector<SourceLocation> locations;
    std::vector<const SourceLibrary*> libraries;
    CapturedSyntaxTrees result;
    uint64_t remaining = limits.maxObjects;
    auto consume = [&]() {
        if (!remaining)
            return false;
        remaining--;
        return true;
    };
    auto syntax = [&](const syntax::SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        if (auto it = result.syntaxIds.find(&node); it != result.syntaxIds.end())
            return it->second;
        if (!consume())
            return fail("syntax discovery limit exceeded");
        SyntaxId id{nodes.size() + 1};
        nodes.push_back(&node);
        result.syntaxIds.emplace(&node, id);
        return id;
    };
    auto token = [&](parsing::Token value) -> nonstd::expected<TokenId, std::string> {
        if (!consume())
            return fail("token discovery limit exceeded");
        tokens.push_back(value);
        return TokenId{tokens.size()};
    };
    auto source = [&](BufferID id) -> nonstd::expected<SourceId, std::string> {
        if (auto it = result.sourceIds.find(id); it != result.sourceIds.end())
            return SourceId{it->second};
        if (!consume())
            return fail("source discovery limit exceeded");
        buffers.push_back(id);
        result.sourceIds.emplace(id, buffers.size());
        return SourceId{buffers.size()};
    };
    auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
        if (value == SourceLocation{})
            return LocationId{};
        if (auto it = result.locationIds.find(value); it != result.locationIds.end())
            return it->second;
        if (!consume())
            return fail("location discovery limit exceeded");
        locations.push_back(value);
        LocationId id{locations.size()};
        result.locationIds.emplace(value, id);
        return id;
    };
    auto library = [&](const SourceLibrary& value) -> nonstd::expected<LibraryId, std::string> {
        if (auto it = result.libraryIds.find(&value); it != result.libraryIds.end())
            return it->second;
        if (!consume())
            return fail("library discovery limit exceeded");
        libraries.push_back(&value);
        LibraryId id{libraries.size()};
        result.libraryIds.emplace(&value, id);
        return id;
    };
    // Values have no outgoing source or syntax edges. They are encoded directly
    // into the common value table after token integer IDs have been assigned.
    auto deferredValue = [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
        return ValueId{1};
    };
    SyntaxTreeCaptureContext discover{syntax, token, source, library, location, deferredValue};
    for (auto [id, tree] : trees) {
        if (!id.value || !tree || &tree->sourceManager() != &manager ||
            !owners.insert(id.value).second || !nativeTrees.insert(tree).second)
            return fail("invalid or duplicate syntax tree capture input");
        roots.push_back(&tree->root());
        auto state = captureSyntaxTreeState(*tree, discover, limits);
        if (!state)
            return fail(state.error());
    }
    for (auto node : extraNodes) {
        if (!node)
            return fail("null additional syntax node");
        if (auto id = syntax(*node); !id)
            return fail(id.error());
    }
    for (auto value : extraLocations) {
        if (auto id = location(value); !id)
            return fail(id.error());
    }
    for (auto value : extraLibraries) {
        if (!value)
            return fail("null additional source library");
        if (auto id = library(*value); !id)
            return fail(id.error());
    }
    auto captured = captureSyntaxGraph(manager, roots, buffers, nodes, tokens, limits, locations);
    if (!captured)
        return fail(captured.error());
    for (auto native : libraries) {
        auto& saved = captured->graph.sources.libraries;
        auto it = std::ranges::find(saved, native->name, &SourceLibrary::name);
        if (it != saved.end()) {
            if (it->priority != native->priority || it->isDefault != native->isDefault ||
                it->includeDirs != native->includeDirs)
                return fail("conflicting syntax tree library metadata");
            result.libraryIds[native] = LibraryId{uint64_t(it - saved.begin()) + 1};
        }
        else {
            if (saved.size() >= limits.source.maxSources)
                return fail("source library limit exceeded");
            saved.push_back(*native);
            result.libraryIds[native] = LibraryId{saved.size()};
        }
    }
    auto encoded = encodeSyntaxGraph(captured->graph, limits);
    if (!encoded)
        return fail(encoded.error());
    result.records = std::move(encoded->records);
    result.syntaxIds = std::move(captured->syntaxIds);
    result.sourceIds = std::move(captured->sourceIds);
    for (auto& [native, id] : result.locationIds)
        id = encoded->locations[size_t(captured->extraLocations[size_t(id.value - 1)].value)];
    auto strings = RecordStringTable::create(result.records, limits.maxObjects, limits.maxBytes);
    auto values = RecordValueTable::create(result.records, getTreeValueLimits(limits));
    if (!strings)
        return fail(strings.error());
    if (!values)
        return fail(values.error());
    auto intern = [&](std::string_view text) { return strings->intern(text, result.records); };
    auto resolveSyntax =
        [&](const syntax::SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        auto it = result.syntaxIds.find(&node);
        if (it == result.syntaxIds.end())
            return fail("undiscovered syntax tree node");
        return it->second;
    };
    auto resolveSource = [&](BufferID id) -> nonstd::expected<SourceId, std::string> {
        auto it = result.sourceIds.find(id);
        if (it == result.sourceIds.end())
            return fail("undiscovered syntax tree source");
        return SourceId{it->second};
    };
    auto resolveLocation = [&](SourceLocation native) -> nonstd::expected<LocationId, std::string> {
        if (native == SourceLocation{})
            return LocationId{};
        auto it = result.locationIds.find(native);
        if (it == result.locationIds.end())
            return fail("undiscovered syntax tree location");
        return it->second;
    };
    auto resolveLibrary =
        [&](const SourceLibrary& native) -> nonstd::expected<LibraryId, std::string> {
        auto it = result.libraryIds.find(&native);
        if (it == result.libraryIds.end())
            return fail("undiscovered syntax tree library");
        return it->second;
    };
    auto value = [&](const ConstantValue& constant) {
        return values->intern(constant, *strings, result.records);
    };
    for (size_t i = 0; i < trees.size(); i++) {
        auto resolveToken = [&](parsing::Token native) -> nonstd::expected<TokenId, std::string> {
            if (native != tokens[i])
                return fail("syntax tree EOF changed during capture");
            return captured->extraTokens[i];
        };
        SyntaxTreeCaptureContext context{resolveSyntax,  resolveToken,    resolveSource,
                                         resolveLibrary, resolveLocation, value};
        auto state = captureSyntaxTreeState(*trees[i].tree, context, limits);
        if (!state)
            return fail(state.error());
        auto records = encodeSyntaxTreeState(trees[i].id, state->view(), intern, limits);
        if (!records)
            return fail(records.error());
        for (auto& record : *records)
            result.records.push_back(std::move(record));
    }
    return result;
}

} // namespace slang::serialization::detail
