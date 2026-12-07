// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxGraphCodec.h"

#include "RecordStringTable.h"

#include "slang/serialization/CompiledUnitFormat.h"

namespace slang::serialization::detail {

nonstd::expected<EncodedSyntaxGraph, std::string> encodeSyntaxGraph(
    const SyntaxGraph& graph, const SyntaxGraphLimits& limits,
    std::span<const std::string_view> extraStrings) {
    auto valid = validateSyntaxGraph(graph, limits);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    uint64_t extraBytes = limits.maxBytes;
    if (extraStrings.size() > limits.maxObjects)
        return nonstd::make_unexpected("extra graph string count limit exceeded"s);
    for (auto text : extraStrings) {
        if (text.size() > extraBytes)
            return nonstd::make_unexpected("extra graph string byte limit exceeded"s);
        extraBytes -= text.size();
    }
    auto source = encodeSourceGraph(graph.sources, graph.locations, limits.source);
    if (!source)
        return nonstd::make_unexpected(source.error());
    EncodedSyntaxGraph result;
    result.records = std::move(source->records);
    result.roots = graph.roots;
    result.locations.push_back({});
    result.locations.insert(result.locations.end(), source->locations.begin(),
                            source->locations.end());
    auto strings = RecordStringTable::create(result.records, limits.maxObjects, limits.maxBytes);
    if (!strings)
        return nonstd::make_unexpected(strings.error());
    result.strings.push_back({});
    for (auto& text : graph.strings) {
        auto id = strings->intern(text, result.records);
        if (!id)
            return nonstd::make_unexpected(id.error());
        result.strings.push_back(*id);
    }
    for (auto text : extraStrings) {
        auto id = strings->intern(text, result.records);
        if (!id)
            return nonstd::make_unexpected(id.error());
        result.extraStrings.push_back(*id);
    }
    for (size_t i = 0; i < graph.integers.size(); i++)
        result.records.push_back(
            {RecordKind::IntegerValue, i + 1, encodeInteger(graph.integers[i])});
    for (size_t i = 0; i < graph.syntax.size(); i++)
        result.records.push_back({RecordKind::SyntaxNode, i + 1, encodeSyntax(graph.syntax[i])});
    for (size_t i = 0; i < graph.tokens.size(); i++) {
        auto value = graph.tokens[i];
        value.rawText = result.strings[size_t(value.rawText.value)];
        value.stringValue = result.strings[size_t(value.stringValue.value)];
        value.location = result.locations[size_t(value.location.value)];
        result.records.push_back({RecordKind::Token, i + 1, encodeToken(value)});
    }
    for (size_t i = 0; i < graph.trivia.size(); i++) {
        auto value = graph.trivia[i];
        value.rawText = result.strings[size_t(value.rawText.value)];
        value.location = result.locations[size_t(value.location.value)];
        result.records.push_back({RecordKind::Trivia, i + 1, encodeTrivia(value)});
    }
    return result;
}
} // namespace slang::serialization::detail
