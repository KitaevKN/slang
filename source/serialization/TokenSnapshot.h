// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>
#include <variant>

#include "slang/parsing/Token.h"

namespace slang::serialization::detail {

// Owning token data, independent of source text and producer allocation layout.
// Kind codes here are runtime enums; a wire codec must map them explicitly.
struct TokenSnapshot {
    parsing::TokenKind kind = parsing::TokenKind::Unknown;
    bool valid = false;
    bool missing = false;
    parsing::NumericTokenFlags numericFlags;
    std::string rawText;
    std::variant<std::monostate, std::string, SVInt, double, logic_t, syntax::SyntaxKind,
                 parsing::KnownSystemName>
        value;
};

// Only raw trivia has independent text/location state. Syntax and skipped-token
// edges are collected separately and supplied after graph identity fixups.
struct TriviaSnapshot {
    parsing::TriviaKind kind = parsing::TriviaKind::Unknown;
    std::string rawText;
    bool hasExplicitLocation = false;
};

struct SLANG_EXPORT TokenSnapshotAccess {
    static nonstd::expected<void, std::string> validate(const TokenSnapshot& snapshot);
    static TokenSnapshot capture(parsing::Token token);
    static TriviaSnapshot captureTrivia(const parsing::Trivia& trivia);
    static nonstd::expected<parsing::Trivia, std::string> restoreTrivia(
        BumpAllocator& alloc, const TriviaSnapshot& snapshot,
        std::optional<SourceLocation> explicitLocation = {},
        std::span<const parsing::Token> tokens = {}, syntax::SyntaxNode* syntax = nullptr);

    // Location and trivia references must already belong to the receiving graph.
    // Raw text and literal values are copied into the receiving allocator.
    static nonstd::expected<parsing::Token, std::string> restore(BumpAllocator& alloc,
                                                                 const TokenSnapshot& snapshot,
                                                                 SourceLocation location,
                                                                 const parsing::TriviaView& trivia);
};

} // namespace slang::serialization::detail
