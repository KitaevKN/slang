// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxTreeRestore.h"

#include "CompilationRegistrationSnapshot.h"
#include "SyntaxTreeCodec.h"
#include "SyntaxTreeGraph.h"

namespace slang::serialization::detail {

nonstd::expected<RestoredSyntaxTrees, std::string> RestoredSyntaxTrees::restore(
    ast::Compilation& compilation, SourceManager& manager, const RecordTableView& view,
    const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto groups = indexSyntaxTrees(view, limits.maxObjects);
    if (!groups)
        return fail(groups.error());
    std::vector<SyntaxId> roots;
    for (auto& group : *groups)
        roots.push_back(group.value.root);
    auto decoded = decodeSyntaxGraph(view, roots, limits);
    if (!decoded)
        return fail(decoded.error());
    auto values = decodeValueGraph(view, getTreeValueLimits(limits));
    if (!values)
        return fail(values.error());
    RestoredSyntaxTrees result;
    result.manager = &manager;
    result.decoded = std::move(*decoded);
    auto string = [&](StringId id) { return result.getString(id); };
    std::vector<SyntaxTreeState> states;
    for (auto& group : *groups) {
        auto state = decodeSyntaxTreeState(view, group, string, limits);
        if (!state)
            return fail(state.error());
        states.push_back(std::move(*state));
    }
    auto libraries = CompilationRegistrationSnapshotAccess::restoreLibraries(
        compilation, result.decoded.graph.sources.libraries);
    if (!libraries)
        return fail(libraries.error());
    result.libraries = std::move(*libraries);
    auto native = restoreSyntaxGraph(manager, result.decoded.graph, result.libraries, limits);
    if (!native)
        return fail(native.error());
    result.native = std::move(*native);
    result.arena = std::shared_ptr<BumpAllocator>(std::move(result.native.alloc));
    // Semantic caches retain these pointers after the identity reader is gone.
    // Move each decoded value into the compilation's ordinary constant pool.
    for (auto& [id, index] : values->ids)
        result.values.emplace(id, compilation.allocConstant(std::move(values->values[index])));
    auto syntax = [&](SyntaxId id) { return result.getSyntax(id); };
    auto token = [&](TokenId id) { return result.getToken(id); };
    auto source = [&](SourceId id) { return result.getSource(id); };
    auto library = [&](LibraryId id) { return result.getLibrary(id); };
    auto location = [&](LocationId id) { return result.getLocation(id); };
    auto symbol = [](const Reference&) -> nonstd::expected<const ast::Symbol*, std::string> {
        return nonstd::make_unexpected("semantic symbol in syntax diagnostic"s);
    };
    auto type = [](const Reference&) -> nonstd::expected<const ast::Type*, std::string> {
        return nonstd::make_unexpected("semantic type in syntax diagnostic"s);
    };
    auto constant = [&](ValueId id) -> nonstd::expected<ConstantValue, std::string> {
        auto value = result.getValue(id);
        if (!value)
            return fail("missing syntax diagnostic value");
        return *value;
    };
    SyntaxTreeRestoreContext context{manager,
                                     result.arena,
                                     syntax,
                                     token,
                                     source,
                                     library,
                                     {location, symbol, type, constant, {}}};
    for (size_t i = 0; i < groups->size(); i++) {
        auto tree = restoreSyntaxTreeState(states[i].view(), context, limits);
        if (!tree)
            return fail(tree.error());
        result.trees.emplace((*groups)[i].id.value, std::move(*tree));
    }
    return result;
}

nonstd::expected<std::string_view, std::string> RestoredSyntaxTrees::getString(StringId id) const {
    auto local = decoded.getLocalId(RecordDomain::String, id.value);
    if (!local || !*local)
        return nonstd::make_unexpected("missing restored string"s);
    return decoded.graph.strings[size_t(*local - 1)];
}

nonstd::expected<SourceLocation, std::string> RestoredSyntaxTrees::getLocation(
    LocationId id) const {
    if (!id.value)
        return SourceLocation{};
    auto local = decoded.getLocalId(RecordDomain::Location, id.value);
    if (!local)
        return nonstd::make_unexpected(local.error());
    return native.sources.getLocation(decoded.graph.locations[size_t(*local - 1)]);
}

syntax::SyntaxNode* RestoredSyntaxTrees::getSyntax(SyntaxId id) const {
    auto local = decoded.getLocalId(RecordDomain::Syntax, id.value);
    return local ? native.syntax[size_t(*local)] : nullptr;
}

std::optional<parsing::Token> RestoredSyntaxTrees::getToken(TokenId id) const {
    auto local = decoded.getLocalId(RecordDomain::Token, id.value);
    if (!local || !*local)
        return std::nullopt;
    return native.tokens[size_t(*local)];
}

std::optional<SourceBuffer> RestoredSyntaxTrees::getSource(SourceId id) const {
    auto local = decoded.getLocalId(RecordDomain::Source, id.value);
    if (!local || !*local ||
        !std::holds_alternative<FileSourceRecord>(
            decoded.graph.sources.sources[size_t(*local - 1)]))
        return std::nullopt;
    auto buffer = native.sources.buffers[size_t(*local)];
    return SourceBuffer{manager->getSourceText(buffer), manager->getLibraryFor(buffer), buffer};
}

const SourceLibrary* RestoredSyntaxTrees::getLibrary(LibraryId id) const {
    auto local = decoded.getLocalId(RecordDomain::Library, id.value);
    return local && *local ? libraries[size_t(*local - 1)] : nullptr;
}

std::shared_ptr<syntax::SyntaxTree> RestoredSyntaxTrees::getTree(ObjectId id) const {
    auto it = trees.find(id.value);
    return it == trees.end() ? nullptr : it->second;
}

} // namespace slang::serialization::detail
