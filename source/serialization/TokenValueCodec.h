// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "TokenRecords.h"
#include "TokenSnapshot.h"

#include "slang/util/Function.h"

namespace slang::serialization::detail {

// Graph writers own interning and identity; these callbacks are not retained.
SLANG_EXPORT nonstd::expected<TokenPayload, std::string> encodeTokenValue(
    const TokenSnapshot& snapshot, LocationId location, std::span<const TriviaId> trivia,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    function_ref<nonstd::expected<ValueId, std::string>(const SVInt&)> internInteger);

// Typed resolvers must reject missing / wrong-kind records. The integer resolver
// applies its own width and allocation budget before decoding an integer.
// Returned text is copied, so the snapshot never borrows record-image storage.
SLANG_EXPORT nonstd::expected<TokenSnapshot, std::string> decodeTokenValue(
    const TokenPayload& value,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    function_ref<nonstd::expected<SVInt, std::string>(ValueId)> resolveInteger,
    uint64_t maxTextBytes = 1 << 20);

SLANG_EXPORT nonstd::expected<TriviaPayload, std::string> encodeTriviaValue(
    const TriviaSnapshot& snapshot, LocationId location, SyntaxId syntax,
    std::span<const TokenId> tokens,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString);

SLANG_EXPORT nonstd::expected<TriviaSnapshot, std::string> decodeTriviaValue(
    const TriviaPayload& value,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    uint64_t maxTextBytes = 1 << 20);

} // namespace slang::serialization::detail
