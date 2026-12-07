// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PreprocessorMetadataCodec.h"

#include "slang/syntax/AllSyntax.h"
#include "slang/util/String.h"

namespace slang::serialization::detail {
using namespace parsing;
using namespace syntax;

nonstd::expected<PreprocessorMetadataPayload, std::string> capturePreprocessorMetadata(
    const PreprocessorMetadata& metadata,
    function_ref<nonstd::expected<SyntaxId, std::string>(const SyntaxNode&)> internSyntax,
    function_ref<nonstd::expected<SourceId, std::string>(BufferID)> internSource) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto nodeId = [&](const SyntaxNode* node) -> nonstd::expected<SyntaxId, std::string> {
        if (!node)
            return fail("null preprocessor metadata node");
        return internSyntax(*node);
    };
    PreprocessorMetadataPayload result;
    for (auto node : metadata.definedMacros) {
        auto id = nodeId(node);
        if (!id)
            return fail(id.error());
        result.definedMacros.push_back(*id);
    }
    for (auto& include : metadata.includeDirectives) {
        auto id = nodeId(include.syntax);
        if (!id)
            return fail(id.error());
        auto source = include.buffer ? internSource(include.buffer.id) : SourceId{};
        if (!source)
            return fail(source.error());
        result.includeDirectives.push_back(
            {*id, std::string(include.path), *source, include.isSystem});
    }
    for (auto& ref : metadata.macroRefs) {
        auto id = nodeId(ref.syntax);
        if (!id)
            return fail(id.error());
        auto definition = nodeId(ref.definition);
        if (!definition)
            return fail(definition.error());
        result.macroRefs.push_back({*id, *definition});
    }
    for (auto buffer : metadata.sourceBufferIds) {
        if (!buffer.valid())
            return fail("invalid preprocessor source buffer");
        auto id = internSource(buffer);
        if (!id)
            return fail(id.error());
        result.sourceBufferIds.push_back(*id);
    }
    return result;
}

nonstd::expected<void, std::string> validatePreprocessorMetadata(
    const PreprocessorMetadataPayload& value,
    function_ref<std::optional<SyntaxKind>(SyntaxId)> syntaxKind,
    function_ref<bool(SourceId)> isFileSource, uint64_t maxItems, uint64_t maxBytes) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    for (auto count : {value.definedMacros.size(), value.includeDirectives.size(),
                       value.macroRefs.size(), value.sourceBufferIds.size()}) {
        if (count > maxItems)
            return fail("preprocessor metadata item limit exceeded");
        maxItems -= count;
    }
    auto kind = [&](SyntaxId id) { return id.value ? syntaxKind(id) : std::nullopt; };
    for (auto id : value.definedMacros) {
        if (kind(id) != SyntaxKind::DefineDirective)
            return fail("invalid preprocessor macro definition reference");
    }
    for (auto& include : value.includeDirectives) {
        if (kind(include.syntax) != SyntaxKind::IncludeDirective)
            return fail("invalid preprocessor include syntax reference");
        if (include.buffer.value && !isFileSource(include.buffer))
            return fail("invalid preprocessor include source reference");
        if (include.path.size() > maxBytes)
            return fail("preprocessor metadata text limit exceeded");
        maxBytes -= include.path.size();
    }
    for (auto& ref : value.macroRefs) {
        auto k = kind(ref.syntax);
        if (k != SyntaxKind::MacroUsage && k != SyntaxKind::UndefDirective)
            return fail("invalid preprocessor macro usage reference");
        if (kind(ref.definition) != SyntaxKind::DefineDirective)
            return fail("invalid preprocessor active definition reference");
    }
    for (auto id : value.sourceBufferIds) {
        if (!id.value || !isFileSource(id))
            return fail("invalid preprocessor ordered source reference");
    }
    return {};
}

nonstd::expected<PreprocessorMetadata, std::string> restorePreprocessorMetadata(
    BumpAllocator& alloc, const PreprocessorMetadataPayload& value,
    function_ref<SyntaxNode*(SyntaxId)> resolveSyntax,
    function_ref<std::optional<SourceBuffer>(SourceId)> resolveSource, uint64_t maxItems,
    uint64_t maxBytes) {
    auto valid = validatePreprocessorMetadata(
        value,
        [&](SyntaxId id) -> std::optional<SyntaxKind> {
            auto node = resolveSyntax(id);
            return node ? std::optional(node->kind) : std::nullopt;
        },
        [&](SourceId id) {
            auto source = resolveSource(id);
            return source && bool(*source);
        },
        maxItems, maxBytes);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    PreprocessorMetadata result;
    for (auto id : value.definedMacros)
        result.definedMacros.push_back(&resolveSyntax(id)->as<DefineDirectiveSyntax>());
    for (auto& include : value.includeDirectives) {
        auto path = alloc.copyFrom<char>(include.path);
        result.includeDirectives.push_back(
            {&resolveSyntax(include.syntax)->as<IncludeDirectiveSyntax>(), toStringView(path),
             include.buffer.value ? *resolveSource(include.buffer) : SourceBuffer{},
             include.isSystem});
    }
    for (auto& ref : value.macroRefs)
        result.macroRefs.push_back({resolveSyntax(ref.syntax),
                                    &resolveSyntax(ref.definition)->as<DefineDirectiveSyntax>()});
    for (auto id : value.sourceBufferIds)
        result.sourceBufferIds.push_back(resolveSource(id)->id);
    return result;
}

} // namespace slang::serialization::detail
