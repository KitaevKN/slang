// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SourceRecords.h"
#include "SyntaxOptions.h"

namespace slang::serialization::detail {

SLANG_EXPORT bool validateSyntaxOptionsPayload(std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeSyntaxOptions(
    const SyntaxOptions& value,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString);
SLANG_EXPORT nonstd::expected<SyntaxOptions, std::string> decodeSyntaxOptions(
    std::span<const byte> payload,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    uint64_t maxItems = 1'000'000, uint64_t maxBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
