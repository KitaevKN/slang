// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>

#include "slang/parsing/Lexer.h"
#include "slang/parsing/Parser.h"
#include "slang/parsing/Preprocessor.h"

namespace slang::serialization::detail {

struct SyntaxOptions {
    struct Comment {
        std::string directive;
        uint32_t kind;
        std::string endRegion;
    };
    struct CommentGroup {
        std::string name;
        std::vector<Comment> comments;
    };
    struct Lexer {
        uint32_t maxErrors;
        LanguageVersion languageVersion;
        bool enableLegacyProtect;
        bool allowMacroTrailingSpace;
        std::vector<CommentGroup> commentHandlers;
    };
    struct Preprocessor {
        uint32_t maxIncludeDepth;
        LanguageVersion languageVersion;
        std::string predefineSource;
        std::vector<std::string> predefines;
        std::vector<std::string> undefines;
        std::vector<std::filesystem::path> additionalIncludePaths;
        std::vector<std::string> ignoreDirectives;
        std::vector<std::pair<std::string, parsing::KeywordVersion>> keywordMapping;
        bool allowMissingProtectedScopeEnd;
    };
    std::optional<Lexer> lexer;
    std::optional<Preprocessor> preprocessor;
    std::optional<parsing::ParserOptions> parser;
};

// Captures the three syntax-related option types, not unrelated entries in Bag.
SLANG_EXPORT nonstd::expected<SyntaxOptions, std::string> captureSyntaxOptions(const Bag& options);
SLANG_EXPORT nonstd::expected<void, std::string> validateSyntaxOptions(
    const SyntaxOptions& options, uint64_t maxItems = 1'000'000,
    uint64_t maxBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<Bag, std::string> restoreSyntaxOptions(BumpAllocator& alloc,
                                                                     const SyntaxOptions& options,
                                                                     uint64_t maxItems = 1'000'000,
                                                                     uint64_t maxBytes = uint64_t(1)
                                                                                         << 30);

} // namespace slang::serialization::detail
