// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "RecordValueTable.h"
#include "SyntaxOptionsRecords.h"
#include "SyntaxTreeCodec.h"
#include "SyntaxTreeGraph.h"

namespace slang::serialization::detail {

nonstd::expected<std::vector<OwnedRecord>, std::string> encodeSyntaxTreeGraph(
    const SyntaxTreeGraph& value, const SyntaxGraphLimits& limits) {
    auto valid = validateSyntaxTreeGraph(value, limits);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    auto encoded = encodeSyntaxGraph(value.graph, limits);
    if (!encoded)
        return nonstd::make_unexpected(encoded.error());
    auto strings = RecordStringTable::create(encoded->records, limits.maxObjects, limits.maxBytes);
    if (!strings)
        return nonstd::make_unexpected(strings.error());
    auto intern = [&](std::string_view text) { return strings->intern(text, encoded->records); };
    auto tree = encodeTreeMetadata(value.tree);
    if (!tree)
        return nonstd::make_unexpected(tree.error());
    auto pp = encodePreprocessorMetadata(value.preprocessor, intern);
    if (!pp)
        return nonstd::make_unexpected(pp.error());
    auto options = encodeSyntaxOptions(value.options, intern);
    if (!options)
        return nonstd::make_unexpected(options.error());
    auto values = RecordValueTable::create(encoded->records, getTreeValueLimits(limits));
    if (!values)
        return nonstd::make_unexpected(values.error());
    std::vector<ValueId> valueIds(1);
    for (auto& constant : value.diagnosticValues) {
        auto id = values->intern(constant, *strings, encoded->records);
        if (!id)
            return nonstd::make_unexpected(id.error());
        valueIds.push_back(*id);
    }
    auto diagnostics = value.diagnostics;
    auto location = [&](LocationId& id) { id = encoded->locations[size_t(id.value)]; };
    for (auto& node : diagnostics.nodes) {
        location(node.location);
        for (auto& [begin, end] : node.ranges) {
            location(begin);
            location(end);
        }
        for (auto& arg : node.args) {
            if (auto id = std::get_if<ValueId>(&arg))
                *id = valueIds[size_t(id->value)];
        }
    }
    auto diagnosticBytes = encodeDiagnostics(diagnostics, intern, {},
                                             {limits.maxObjects, limits.maxEdges, limits.maxBytes,
                                              limits.maxDepth});
    if (!diagnosticBytes)
        return nonstd::make_unexpected(diagnosticBytes.error());
    encoded->records.push_back({RecordKind::Diagnostics, 0, std::move(*diagnosticBytes)});
    encoded->records.push_back({RecordKind::SyntaxOptions, 0, std::move(*options)});
    encoded->records.push_back({RecordKind::SyntaxTreeMetadata, 0, std::move(*tree)});
    encoded->records.push_back({RecordKind::PreprocessorMetadata, 0, std::move(*pp)});
    return std::move(encoded->records);
}

nonstd::expected<std::shared_ptr<syntax::SyntaxTree>, std::string> restoreSyntaxTreeGraph(
    SourceManager& manager, const SyntaxTreeGraph& value,
    std::span<const SourceLibrary* const> libraries, const SyntaxGraphLimits& limits) {
    auto valid = validateSyntaxTreeGraph(value, limits);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    auto native = restoreSyntaxGraph(manager, value.graph, libraries, limits);
    if (!native)
        return nonstd::make_unexpected(native.error());
    auto syntax = [&](SyntaxId id) -> syntax::SyntaxNode* {
        return id.value < native->syntax.size() ? native->syntax[size_t(id.value)] : nullptr;
    };
    auto token = [&](TokenId id) -> std::optional<parsing::Token> {
        if (!id.value || id.value >= native->tokens.size())
            return std::nullopt;
        return native->tokens[size_t(id.value)];
    };
    auto source = [&](SourceId id) -> std::optional<SourceBuffer> {
        if (!id.value || id.value >= native->sources.buffers.size() ||
            !std::holds_alternative<FileSourceRecord>(
                value.graph.sources.sources[size_t(id.value - 1)]))
            return std::nullopt;
        auto buffer = native->sources.buffers[size_t(id.value)];
        return SourceBuffer{manager.getSourceText(buffer), manager.getLibraryFor(buffer), buffer};
    };
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        if (!id.value)
            return SourceLocation{};
        return native->sources.getLocation(value.graph.locations[size_t(id.value - 1)]);
    };
    auto symbol = [](const Reference&) -> nonstd::expected<const ast::Symbol*, std::string> {
        return nonstd::make_unexpected("semantic symbol in syntax diagnostic"s);
    };
    auto type = [](const Reference&) -> nonstd::expected<const ast::Type*, std::string> {
        return nonstd::make_unexpected("semantic type in syntax diagnostic"s);
    };
    auto constant = [&](ValueId id) -> nonstd::expected<ConstantValue, std::string> {
        return value.diagnosticValues[size_t(id.value - 1)];
    };
    auto library = [&](LibraryId id) -> const SourceLibrary* {
        return id.value && id.value <= libraries.size() ? libraries[size_t(id.value - 1)] : nullptr;
    };
    std::shared_ptr<BumpAllocator> arena(std::move(native->alloc));
    SyntaxTreeRestoreContext context{manager,
                                     std::move(arena),
                                     syntax,
                                     token,
                                     source,
                                     library,
                                     {location, symbol, type, constant, {}}};
    return restoreSyntaxTreeState({{value.tree.root, value.tree.library, value.tree.isLibraryUnit},
                                   value.tree.parser,
                                   value.preprocessor,
                                   value.options,
                                   value.diagnostics},
                                  context, limits);
}

} // namespace slang::serialization::detail
