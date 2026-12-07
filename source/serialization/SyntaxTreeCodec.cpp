// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxTreeCodec.h"

#include "SyntaxOptionsRecords.h"
#include "SyntaxTreeSnapshot.h"

namespace slang::serialization::detail {
namespace {
bool validSyntaxDiagnostics(const DiagnosticGraph& graph) {
    for (auto& node : graph.nodes) {
        if (node.phase != DiagnosticPhase::Syntax || node.symbol.tag != ReferenceTag::Null)
            return false;
        for (auto& arg : node.args)
            if (std::holds_alternative<Reference>(arg))
                return false;
    }
    return true;
}
nonstd::expected<void, std::string> checkMetadataBudget(SyntaxTreeStateView value,
                                                        const SyntaxGraphLimits& limits) {
    uint64_t edges = limits.maxEdges;
    for (auto count :
         {size_t(3), value.parser.nodeMeta.size(), value.parser.decls.size(),
          value.parser.refs.size(), value.parser.enumTypes.size(),
          value.preprocessor.definedMacros.size(), value.preprocessor.includeDirectives.size(),
          value.preprocessor.includeDirectives.size(), value.preprocessor.macroRefs.size(),
          value.preprocessor.macroRefs.size(), value.preprocessor.sourceBufferIds.size()}) {
        if (count > edges)
            return nonstd::make_unexpected("syntax tree metadata edge limit exceeded"s);
        edges -= count;
    }
    return {};
}
} // namespace

nonstd::expected<SyntaxTreeState, std::string> captureSyntaxTreeState(
    const syntax::SyntaxTree& tree, const SyntaxTreeCaptureContext& context,
    const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    const auto& parser = tree.getMetadata();
    const auto& pp = tree.getPreprocessorMetadata();
    uint64_t edges = limits.maxEdges;
    for (auto count : {size_t(3), parser.nodeMeta.size(), parser.decls.size(), parser.refs.size(),
                       parser.enumTypes.size(), pp.definedMacros.size(),
                       pp.includeDirectives.size(), pp.includeDirectives.size(),
                       pp.macroRefs.size(), pp.macroRefs.size(), pp.sourceBufferIds.size()}) {
        if (count > edges)
            return fail("syntax tree metadata edge limit exceeded");
        edges -= count;
    }
    auto root = context.syntax(tree.root());
    if (!root)
        return fail(root.error());
    if (!root->value)
        return fail("missing captured syntax tree root");
    LibraryId library;
    if (auto nativeLibrary = tree.getSourceLibrary()) {
        auto id = context.library(*nativeLibrary);
        if (!id)
            return fail(id.error());
        if (!id->value)
            return fail("missing captured syntax tree library");
        library = *id;
    }
    auto parserState = captureParserMetadata(parser, context.syntax, context.token);
    if (!parserState)
        return fail(parserState.error());
    auto ppState = capturePreprocessorMetadata(pp, context.syntax, context.source);
    if (!ppState)
        return fail(ppState.error());
    auto options = captureSyntaxOptions(tree.options());
    if (!options)
        return fail(options.error());
    auto validOptions = validateSyntaxOptions(*options, limits.maxEdges, limits.maxBytes);
    if (!validOptions)
        return fail(validOptions.error());
    auto symbol = [&](const ast::Symbol&) -> nonstd::expected<Reference, std::string> {
        return fail("semantic symbol in syntax diagnostic");
    };
    auto type = [&](const ast::Type&) -> nonstd::expected<Reference, std::string> {
        return fail("semantic type in syntax diagnostic");
    };
    DiagnosticCaptureContext diagnosticsContext{context.location, symbol, type, context.value, {}};
    auto diagnostics =
        captureDiagnostics(SyntaxTreeSnapshotAccess::diagnostics(tree), diagnosticsContext,
                           {limits.maxObjects, limits.maxEdges, limits.maxBytes, limits.maxDepth});
    if (!diagnostics)
        return fail(diagnostics.error());
    if (!validSyntaxDiagnostics(*diagnostics))
        return fail("semantic diagnostic in syntax tree state");
    return SyntaxTreeState{{*root, library, tree.isLibraryUnit},
                           std::move(*parserState),
                           std::move(*ppState),
                           std::move(*options),
                           std::move(*diagnostics)};
}

nonstd::expected<std::array<OwnedRecord, 5>, std::string> encodeSyntaxTreeState(
    ObjectId owner, SyntaxTreeStateView value,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    const SyntaxGraphLimits& limits) {
    if (!owner.value || !validSyntaxDiagnostics(value.diagnostics))
        return nonstd::make_unexpected("invalid syntax tree state"s);
    auto budget = checkMetadataBudget(value, limits);
    if (!budget)
        return nonstd::make_unexpected(budget.error());
    auto validOptions = validateSyntaxOptions(value.options, limits.maxEdges, limits.maxBytes);
    if (!validOptions)
        return nonstd::make_unexpected(validOptions.error());
    auto tree = encodeSyntaxTreePayload(value.tree);
    if (!tree)
        return nonstd::make_unexpected(tree.error());
    std::array<OwnedRecord, 5> result;
    result[0] = {RecordKind::SyntaxTree, owner.value, std::move(*tree)};
    uint64_t remaining = limits.maxBytes;
    size_t index = 1;
    auto append = [&](RecordKind kind, nonstd::expected<std::vector<byte>, std::string> body)
        -> nonstd::expected<void, std::string> {
        if (!body)
            return nonstd::make_unexpected(body.error());
        if (body->size() > remaining)
            return nonstd::make_unexpected("syntax tree state byte limit exceeded"s);
        remaining -= body->size();
        auto bytes = encodeTreeState(kind, owner, *body);
        if (!bytes)
            return nonstd::make_unexpected(bytes.error());
        result[index++] = {kind, 0, std::move(*bytes)};
        return {};
    };
    auto added = append(RecordKind::TreeParserState, encodeParserMetadata(value.parser));
    if (!added)
        return nonstd::make_unexpected(added.error());
    added = append(RecordKind::TreePreprocessorState,
                   encodePreprocessorMetadata(value.preprocessor, internString));
    if (!added)
        return nonstd::make_unexpected(added.error());
    added = append(RecordKind::TreeOptionsState, encodeSyntaxOptions(value.options, internString));
    if (!added)
        return nonstd::make_unexpected(added.error());
    added = append(RecordKind::TreeDiagnosticState,
                   encodeDiagnostics(value.diagnostics, internString, {},
                                     {limits.maxObjects, limits.maxEdges, limits.maxBytes,
                                      limits.maxDepth}));
    if (!added)
        return nonstd::make_unexpected(added.error());
    return result;
}

nonstd::expected<SyntaxTreeState, std::string> decodeSyntaxTreeState(
    const RecordTableView& view, const SyntaxTreeRecordGroup& group,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    const SyntaxGraphLimits& limits) {
    auto object = view.find(RecordDomain::Object, group.id.value);
    if (!object || view.getRecords()[*object].kind != uint32_t(RecordKind::SyntaxTree))
        return nonstd::make_unexpected("missing syntax tree object"s);
    auto tree = decodeSyntaxTreePayload(view.getPayload(*object));
    if (!tree || *tree != group.value)
        return nonstd::make_unexpected("syntax tree group does not match object"s);
    std::array<std::span<const byte>, 4> bodies;
    size_t i = 0;
    uint64_t remaining = limits.maxBytes;
    for (auto [index, kind] : {std::pair(group.parser, RecordKind::TreeParserState),
                               {group.preprocessor, RecordKind::TreePreprocessorState},
                               {group.options, RecordKind::TreeOptionsState},
                               {group.diagnostics, RecordKind::TreeDiagnosticState}}) {
        if (index >= view.getRecords().size() || view.getRecords()[index].kind != uint32_t(kind))
            return nonstd::make_unexpected("invalid syntax tree state index"s);
        auto state = decodeTreeState(kind, view.getPayload(index), remaining);
        if (!state || state->owner != group.id)
            return nonstd::make_unexpected("invalid syntax tree state owner or size"s);
        remaining -= state->body.size();
        bodies[i++] = state->body;
    }
    auto parser = decodeParserMetadata(bodies[0], limits.maxEdges);
    if (!parser)
        return nonstd::make_unexpected(parser.error());
    auto pp = decodePreprocessorMetadata(bodies[1], resolveString, limits.maxEdges,
                                         limits.maxBytes);
    if (!pp)
        return nonstd::make_unexpected(pp.error());
    auto options = decodeSyntaxOptions(bodies[2], resolveString, limits.maxEdges, limits.maxBytes);
    if (!options)
        return nonstd::make_unexpected(options.error());
    auto diagnostics = decodeDiagnostics(bodies[3], resolveString, {},
                                         {limits.maxObjects, limits.maxEdges, limits.maxBytes,
                                          limits.maxDepth});
    if (!diagnostics)
        return nonstd::make_unexpected(diagnostics.error());
    if (!validSyntaxDiagnostics(*diagnostics))
        return nonstd::make_unexpected("semantic diagnostic in syntax tree state"s);
    return SyntaxTreeState{*tree, std::move(*parser), std::move(*pp), std::move(*options),
                           std::move(*diagnostics)};
}

nonstd::expected<std::shared_ptr<syntax::SyntaxTree>, std::string> restoreSyntaxTreeState(
    SyntaxTreeStateView value, const SyntaxTreeRestoreContext& context,
    const SyntaxGraphLimits& limits) {
    if (!context.alloc || !value.tree.root.value || !validSyntaxDiagnostics(value.diagnostics))
        return nonstd::make_unexpected("invalid syntax tree restore context"s);
    auto budget = checkMetadataBudget(value, limits);
    if (!budget)
        return nonstd::make_unexpected(budget.error());
    auto root = context.syntax(value.tree.root);
    if (!root || root->parent)
        return nonstd::make_unexpected("invalid syntax tree root"s);
    const SourceLibrary* library = nullptr;
    if (value.tree.library.value) {
        library = context.library(value.tree.library);
        if (!library)
            return nonstd::make_unexpected("missing syntax tree library"s);
    }
    auto parser = restoreParserMetadata(value.parser, context.syntax, context.token,
                                        limits.maxEdges);
    if (!parser)
        return nonstd::make_unexpected(parser.error());
    auto pp = restorePreprocessorMetadata(*context.alloc, value.preprocessor, context.syntax,
                                          context.source, limits.maxEdges, limits.maxBytes);
    if (!pp)
        return nonstd::make_unexpected(pp.error());
    auto options = restoreSyntaxOptions(*context.alloc, value.options, limits.maxEdges,
                                        limits.maxBytes);
    if (!options)
        return nonstd::make_unexpected(options.error());
    auto diagnostics = restoreDiagnostics(value.diagnostics, context.diagnostics,
                                          {limits.maxObjects, limits.maxEdges, limits.maxBytes,
                                           limits.maxDepth});
    if (!diagnostics)
        return nonstd::make_unexpected(diagnostics.error());
    return SyntaxTreeSnapshotAccess::restore(root, library, context.manager, context.alloc,
                                             std::move(*diagnostics), std::move(*parser),
                                             std::move(*pp), std::move(*options),
                                             value.tree.isLibraryUnit);
}

} // namespace slang::serialization::detail
