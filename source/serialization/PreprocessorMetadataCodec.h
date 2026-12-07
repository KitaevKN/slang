// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SyntaxRecords.h"

#include "slang/parsing/PreprocessorMetadata.h"
#include "slang/syntax/SyntaxKind.h"
#include "slang/util/BumpAllocator.h"
#include "slang/util/Function.h"

namespace slang::serialization::detail {

struct PreprocessorMetadataPayload {
    struct Include {
        SyntaxId syntax;
        std::string path;
        SourceId buffer; // Absent for failed or skipped includes.
        bool isSystem = false;
    };
    struct MacroRef {
        SyntaxId syntax;
        SyntaxId definition;
    };
    std::vector<SyntaxId> definedMacros;
    std::vector<Include> includeDirectives;
    std::vector<MacroRef> macroRefs;
    std::vector<SourceId> sourceBufferIds;
};

SLANG_EXPORT nonstd::expected<PreprocessorMetadataPayload, std::string> capturePreprocessorMetadata(
    const parsing::PreprocessorMetadata& metadata,
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> internSyntax,
    function_ref<nonstd::expected<SourceId, std::string>(BufferID)> internSource);

SLANG_EXPORT nonstd::expected<void, std::string> validatePreprocessorMetadata(
    const PreprocessorMetadataPayload& value,
    function_ref<std::optional<syntax::SyntaxKind>(SyntaxId)> syntaxKind,
    function_ref<bool(SourceId)> isFileSource, uint64_t maxItems = 1'000'000,
    uint64_t maxBytes = uint64_t(1) << 30);

SLANG_EXPORT nonstd::expected<parsing::PreprocessorMetadata, std::string>
restorePreprocessorMetadata(BumpAllocator& alloc, const PreprocessorMetadataPayload& value,
                            function_ref<syntax::SyntaxNode*(SyntaxId)> resolveSyntax,
                            function_ref<std::optional<SourceBuffer>(SourceId)> resolveSource,
                            uint64_t maxItems = 1'000'000, uint64_t maxBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
