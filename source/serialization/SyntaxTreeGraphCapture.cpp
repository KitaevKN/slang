// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "RecordValueTable.h"
#include "SyntaxTreeGraph.h"
#include "SyntaxTreeSnapshot.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<SyntaxTreeGraph, std::string> captureSyntaxTreeGraph(
    const syntax::SyntaxTree& tree, const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    DiagnosticLimits diagnosticLimits{limits.maxObjects, limits.maxEdges, limits.maxBytes,
                                      limits.maxDepth};
    std::vector<SourceLocation> diagnosticLocations;
    std::vector<ConstantValue> diagnosticValues;
    std::vector<OwnedRecord> checkedValues;
    auto strings = RecordStringTable::create({}, limits.maxObjects, limits.maxBytes);
    auto values = RecordValueTable::create({}, getTreeValueLimits(limits));
    if (!strings || !values)
        return fail("invalid tree diagnostic value limits");
    auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
        if (diagnosticLocations.size() >= limits.maxObjects)
            return fail("tree diagnostic location limit");
        diagnosticLocations.push_back(value);
        return LocationId{diagnosticLocations.size()};
    };
    auto symbol = [&](const ast::Symbol&) -> nonstd::expected<Reference, std::string> {
        return fail("semantic symbol in syntax diagnostic");
    };
    auto type = [&](const ast::Type&) -> nonstd::expected<Reference, std::string> {
        return fail("semantic type in syntax diagnostic");
    };
    auto value = [&](const ConstantValue& input) -> nonstd::expected<ValueId, std::string> {
        if (diagnosticValues.size() >= limits.maxObjects)
            return fail("tree diagnostic value limit");
        auto checked = values->intern(input, *strings, checkedValues);
        if (!checked)
            return fail(checked.error());
        diagnosticValues.push_back(input);
        return ValueId{diagnosticValues.size()};
    };
    DiagnosticCaptureContext context{location, symbol, type, value, {}};
    auto diagnostics = captureDiagnostics(SyntaxTreeSnapshotAccess::diagnostics(tree), context,
                                          diagnosticLimits);
    if (!diagnostics)
        return fail(diagnostics.error());
    auto& parser = tree.getMetadata();
    auto& preprocessor = tree.getPreprocessorMetadata();
    uint64_t edges = limits.maxEdges;
    for (auto count : {size_t(1), parser.nodeMeta.size(), parser.decls.size(), parser.refs.size(),
                       parser.enumTypes.size(), preprocessor.definedMacros.size(),
                       preprocessor.includeDirectives.size(), preprocessor.macroRefs.size(),
                       preprocessor.macroRefs.size()}) {
        if (count > edges)
            return fail("tree metadata capture limit exceeded");
        edges -= count;
    }
    std::vector<const syntax::SyntaxNode*> extra;
    for (auto& [node, state] : parser.nodeMeta)
        extra.push_back(node);
    extra.insert(extra.end(), parser.decls.begin(), parser.decls.end());
    extra.insert(extra.end(), parser.refs.begin(), parser.refs.end());
    extra.insert(extra.end(), parser.enumTypes.begin(), parser.enumTypes.end());
    extra.insert(extra.end(), preprocessor.definedMacros.begin(), preprocessor.definedMacros.end());
    std::vector<BufferID> buffers(preprocessor.sourceBufferIds);
    flat_hash_set<BufferID> seen(buffers.begin(), buffers.end());
    for (auto& include : preprocessor.includeDirectives) {
        extra.push_back(include.syntax);
        if (include.buffer && seen.insert(include.buffer.id).second)
            buffers.push_back(include.buffer.id);
    }
    for (auto& ref : preprocessor.macroRefs) {
        extra.push_back(ref.syntax);
        extra.push_back(ref.definition);
    }
    std::array<const syntax::SyntaxNode*, 1> roots{&tree.root()};
    std::array<parsing::Token, 1> tokens{parser.eofToken};
    auto captured = captureSyntaxGraph(tree.sourceManager(), roots, buffers, extra, tokens, limits,
                                       diagnosticLocations);
    if (!captured)
        return fail(captured.error());
    captured->graph.sources.roots.resize(preprocessor.sourceBufferIds.size());
    auto remapLocation = [&](LocationId& id) {
        if (id.value)
            id = captured->extraLocations[size_t(id.value - 1)];
    };
    for (auto& node : diagnostics->nodes) {
        remapLocation(node.location);
        for (auto& [begin, end] : node.ranges) {
            remapLocation(begin);
            remapLocation(end);
        }
    }

    auto nodeId = [&](const syntax::SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        auto it = captured->syntaxIds.find(&node);
        if (it == captured->syntaxIds.end())
            return fail("uncaptured tree metadata node");
        return it->second;
    };
    auto parserPayload = captureParserMetadata(
        parser, nodeId, [&](parsing::Token) -> nonstd::expected<TokenId, std::string> {
            return captured->extraTokens[0];
        });
    if (!parserPayload)
        return fail(parserPayload.error());
    auto ppPayload = capturePreprocessorMetadata(
        preprocessor, nodeId, [&](BufferID id) -> nonstd::expected<SourceId, std::string> {
            auto it = captured->sourceIds.find(id);
            if (it == captured->sourceIds.end())
                return fail("uncaptured tree metadata source");
            return SourceId{it->second};
        });
    if (!ppPayload)
        return fail(ppPayload.error());
    LibraryId libraryId;
    if (auto library = tree.getSourceLibrary()) {
        auto& libraries = captured->graph.sources.libraries;
        for (size_t i = 0; i < libraries.size(); i++) {
            auto& candidate = libraries[i];
            if (candidate.name == library->name) {
                if (candidate.priority != library->priority ||
                    candidate.isDefault != library->isDefault ||
                    candidate.includeDirs != library->includeDirs)
                    return fail("conflicting tree source library metadata");
                libraryId.value = i + 1;
                break;
            }
        }
        if (!libraryId.value) {
            libraries.push_back(*library);
            libraryId.value = libraries.size();
        }
    }
    SyntaxTreeGraph result;
    result.diagnostics = std::move(*diagnostics);
    result.diagnosticValues = std::move(diagnosticValues);
    result.tree = {captured->graph.roots[0], libraryId, tree.isLibraryUnit,
                   std::move(*parserPayload)};
    result.preprocessor = std::move(*ppPayload);
    result.graph = std::move(captured->graph);
    auto options = captureSyntaxOptions(tree.options());
    if (!options)
        return fail(options.error());
    result.options = std::move(*options);
    auto valid = validateSyntaxTreeGraph(result, limits);
    if (!valid)
        return fail(valid.error());
    return result;
}

} // namespace slang::serialization::detail
