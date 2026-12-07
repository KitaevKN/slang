// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SyntaxRecords.h"

#include "slang/parsing/ParserMetadata.h"

namespace slang::serialization::detail {

struct ParserMetadataPayload {
    struct Node {
        SyntaxId syntax;
        uint32_t defaultNetType = 0;
        uint32_t unconnectedDrive = 0;
        bool cellDefine = false;
        std::optional<TimeScale> timeScale;
    };
    std::vector<Node> nodeMeta;
    std::vector<SyntaxId> decls;
    std::vector<SyntaxId> refs;
    std::vector<SyntaxId> enumTypes;
    TokenId eofToken;
    bool hasDefparams = false;
    bool hasBindDirectives = false;
};

// Collect through the common graph identity allocator; metadata-only nodes and
// EOF must already have been registered if these callbacks only perform lookup.
SLANG_EXPORT nonstd::expected<ParserMetadataPayload, std::string> captureParserMetadata(
    const parsing::ParserMetadata& metadata,
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> internSyntax,
    function_ref<nonstd::expected<TokenId, std::string>(parsing::Token)> internToken);

// Validate metadata edges against node / token kinds before publishing objects.
SLANG_EXPORT nonstd::expected<void, std::string> validateParserMetadata(
    const ParserMetadataPayload& value,
    function_ref<std::optional<syntax::SyntaxKind>(SyntaxId)> syntaxKind,
    function_ref<std::optional<parsing::TokenKind>(TokenId)> tokenKind,
    uint64_t maxItems = 1'000'000);

// Imports saved metadata directly, without ParserMetadata::fromSyntax or a visitor.
SLANG_EXPORT nonstd::expected<parsing::ParserMetadata, std::string> restoreParserMetadata(
    const ParserMetadataPayload& value, function_ref<syntax::SyntaxNode*(SyntaxId)> resolveSyntax,
    function_ref<std::optional<parsing::Token>(TokenId)> resolveToken,
    uint64_t maxItems = 1'000'000);

} // namespace slang::serialization::detail
