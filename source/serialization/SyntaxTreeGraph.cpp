// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxTreeGraph.h"

#include "RecordValueTable.h"
#include "SlcuWireEnums.h"
#include "SyntaxOptionsRecords.h"

namespace slang::serialization::detail {

nonstd::expected<SyntaxTreeGraph, std::string> decodeSyntaxTreeGraph(
    const RecordTableView& view, const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    std::optional<size_t> treeIndex, preprocessorIndex, optionsIndex, diagnosticsIndex;
    auto records = view.getRecords();
    for (size_t i = 0; i < records.size(); i++) {
        switch (RecordKind(records[i].kind)) {
            case RecordKind::SyntaxTreeMetadata:
                treeIndex = i;
                break;
            case RecordKind::PreprocessorMetadata:
                preprocessorIndex = i;
                break;
            case RecordKind::Diagnostics:
                diagnosticsIndex = i;
                break;
            case RecordKind::SyntaxOptions:
                optionsIndex = i;
                break;
            default:
                break;
        }
    }
    if (!treeIndex || !preprocessorIndex || !optionsIndex || !diagnosticsIndex)
        return fail("missing syntax tree, preprocessing, options or diagnostics metadata");
    auto tree = decodeTreeMetadata(view.getPayload(*treeIndex), limits.maxEdges);
    if (!tree)
        return fail(tree.error());
    auto decoded = decodeSyntaxGraph(view, std::span(&tree->root, 1), limits);
    if (!decoded)
        return fail(decoded.error());
    auto& graph = decoded->graph;
    auto resolveString = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        auto local = decoded->getLocalId(RecordDomain::String, id.value);
        if (!local || !*local)
            return fail("missing tree metadata string");
        return graph.strings[size_t(*local - 1)];
    };
    auto preprocessor = decodePreprocessorMetadata(view.getPayload(*preprocessorIndex),
                                                   resolveString, limits.maxEdges, limits.maxBytes);
    if (!preprocessor)
        return fail(preprocessor.error());
    auto options = decodeSyntaxOptions(view.getPayload(*optionsIndex), resolveString,
                                       limits.maxEdges, limits.maxBytes);
    if (!options)
        return fail(options.error());
    DiagnosticLimits diagnosticLimits{limits.maxObjects, limits.maxEdges, limits.maxBytes,
                                      limits.maxDepth};
    auto diagnostics = decodeDiagnostics(view.getPayload(*diagnosticsIndex), resolveString, {},
                                         diagnosticLimits);
    if (!diagnostics)
        return fail(diagnostics.error());
    auto values = decodeValueGraph(view, getTreeValueLimits(limits));
    if (!values)
        return fail(values.error());
    auto remap =
        [&]<RecordDomain Domain>(LocalId<Domain>& id) -> nonstd::expected<void, std::string> {
        auto mapped = decoded->getLocalId(Domain, id.value);
        if (!mapped)
            return fail(mapped.error());
        id.value = *mapped;
        return {};
    };
    if (auto ok = remap(tree->root); !ok)
        return fail(ok.error());
    if (auto ok = remap(tree->library); !ok)
        return fail(ok.error());
    if (auto ok = remap(tree->parser.eofToken); !ok)
        return fail(ok.error());
    for (auto& node : tree->parser.nodeMeta) {
        if (auto ok = remap(node.syntax); !ok)
            return fail(ok.error());
    }
    for (auto list : {&tree->parser.decls, &tree->parser.refs, &tree->parser.enumTypes,
                      &preprocessor->definedMacros}) {
        for (auto& id : *list) {
            if (auto ok = remap(id); !ok)
                return fail(ok.error());
        }
    }
    for (auto& include : preprocessor->includeDirectives) {
        if (auto ok = remap(include.syntax); !ok)
            return fail(ok.error());
        if (auto ok = remap(include.buffer); !ok)
            return fail(ok.error());
    }
    for (auto& ref : preprocessor->macroRefs) {
        if (auto ok = remap(ref.syntax); !ok)
            return fail(ok.error());
        if (auto ok = remap(ref.definition); !ok)
            return fail(ok.error());
    }
    for (auto& source : preprocessor->sourceBufferIds) {
        if (auto ok = remap(source); !ok)
            return fail(ok.error());
    }
    std::vector<ConstantValue> diagnosticValues;
    flat_hash_map<uint64_t, ValueId> diagnosticValueIds;
    for (auto& node : diagnostics->nodes) {
        if (auto ok = remap(node.location); !ok)
            return fail(ok.error());
        for (auto& [begin, end] : node.ranges) {
            if (auto ok = remap(begin); !ok)
                return fail(ok.error());
            if (auto ok = remap(end); !ok)
                return fail(ok.error());
        }
        for (auto& arg : node.args) {
            if (auto id = std::get_if<ValueId>(&arg)) {
                auto it = values->ids.find(id->value);
                if (it == values->ids.end())
                    return fail("missing diagnostic value");
                auto [local, inserted] =
                    diagnosticValueIds.emplace(id->value, ValueId{diagnosticValues.size() + 1});
                if (inserted)
                    diagnosticValues.push_back(std::move(values->values[it->second]));
                *id = local->second;
            }
        }
    }
    SyntaxTreeGraph result{std::move(graph),         std::move(*tree),
                           std::move(*preprocessor), std::move(*options),
                           std::move(*diagnostics),  std::move(diagnosticValues)};
    auto valid = validateSyntaxTreeGraph(result, limits);
    if (!valid)
        return fail(valid.error());
    return result;
}

nonstd::expected<void, std::string> validateSyntaxTreeGraph(const SyntaxTreeGraph& value,
                                                            const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto& graph = value.graph;
    auto& tree = value.tree;
    auto& preprocessor = value.preprocessor;
    auto valid = validateSyntaxGraph(graph, limits);
    if (!valid)
        return fail(valid.error());
    if (graph.roots.size() != 1 || graph.roots[0] != tree.root ||
        tree.library.value > graph.sources.libraries.size())
        return fail("invalid tree root or library association");
    if (graph.sources.roots.size() != preprocessor.sourceBufferIds.size())
        return fail("inconsistent tree source order");
    for (size_t i = 0; i < graph.sources.roots.size(); i++) {
        if (graph.sources.roots[i] != preprocessor.sourceBufferIds[i].value)
            return fail("inconsistent tree source order");
    }
    uint64_t edges = limits.maxEdges;
    for (auto count : {size_t(3), tree.parser.nodeMeta.size(), tree.parser.decls.size(),
                       tree.parser.refs.size(), tree.parser.enumTypes.size(),
                       preprocessor.definedMacros.size(), preprocessor.includeDirectives.size(),
                       preprocessor.includeDirectives.size(), preprocessor.macroRefs.size(),
                       preprocessor.macroRefs.size(), preprocessor.sourceBufferIds.size()}) {
        if (count > edges)
            return fail("syntax tree metadata edge limit exceeded");
        edges -= count;
    }
    auto syntaxKind = [&](SyntaxId id) -> std::optional<syntax::SyntaxKind> {
        if (!id.value || id.value > graph.syntax.size())
            return std::nullopt;
        return WireEnum<syntax::SyntaxKind>::decode(graph.syntax[size_t(id.value - 1)].kind);
    };
    auto parserValid = validateParserMetadata(
        tree.parser, syntaxKind,
        [&](TokenId id) -> std::optional<parsing::TokenKind> {
            if (!id.value || id.value > graph.tokens.size())
                return std::nullopt;
            auto& token = graph.tokens[size_t(id.value - 1)];
            if (!(token.flags & 1))
                return parsing::TokenKind::Unknown;
            return WireEnum<parsing::TokenKind>::decode(token.kind);
        },
        limits.maxEdges);
    if (!parserValid)
        return fail(parserValid.error());
    auto preprocessorValid = validatePreprocessorMetadata(
        preprocessor, syntaxKind,
        [&](SourceId id) {
            return id.value && id.value <= graph.sources.sources.size() &&
                   std::holds_alternative<FileSourceRecord>(
                       graph.sources.sources[size_t(id.value - 1)]);
        },
        limits.maxEdges, limits.maxBytes);
    if (!preprocessorValid)
        return fail(preprocessorValid.error());
    DiagnosticLimits diagnosticLimits{limits.maxObjects, limits.maxEdges, limits.maxBytes,
                                      limits.maxDepth};
    auto diagnosticsValid = validateDiagnostics(value.diagnostics, {}, diagnosticLimits);
    if (!diagnosticsValid)
        return fail(diagnosticsValid.error());
    auto validLocation = [&](LocationId id) { return id.value <= graph.locations.size(); };
    for (auto& node : value.diagnostics.nodes) {
        if (node.phase != DiagnosticPhase::Syntax || node.symbol.tag != ReferenceTag::Null ||
            !validLocation(node.location))
            return fail("invalid syntax diagnostic context");
        for (auto [begin, end] : node.ranges) {
            if (!validLocation(begin) || !validLocation(end))
                return fail("invalid diagnostic range");
        }
        for (auto& arg : node.args) {
            if (std::holds_alternative<Reference>(arg))
                return fail("semantic type in syntax diagnostic");
            if (auto id = std::get_if<ValueId>(&arg);
                id && id->value > value.diagnosticValues.size())
                return fail("missing tree diagnostic value");
        }
    }
    if (value.diagnosticValues.size() > limits.maxObjects)
        return fail("tree value count limit");
    std::vector<OwnedRecord> checked;
    auto strings = RecordStringTable::create({}, limits.maxObjects, limits.maxBytes);
    auto values = RecordValueTable::create({}, getTreeValueLimits(limits));
    if (!strings || !values)
        return fail("invalid tree value limits");
    for (auto& constant : value.diagnosticValues) {
        auto id = values->intern(constant, *strings, checked);
        if (!id)
            return fail(id.error());
    }
    return validateSyntaxOptions(value.options, limits.maxEdges, limits.maxBytes);
}

} // namespace slang::serialization::detail
