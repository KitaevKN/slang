// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "TokenRecords.h"

namespace slang::serialization::detail {

struct SyntaxElement {
    RecordDomain domain = RecordDomain::None;
    uint64_t id = 0;
    bool operator==(const SyntaxElement&) const = default;
};

struct SyntaxPayload {
    uint32_t kind = 0;
    bool containsEnum = false;
    SyntaxId parent;
    std::vector<std::vector<SyntaxElement>> fields;
    bool operator==(const SyntaxPayload&) const = default;
};

// Validate shape and reference categories. Existence, concrete child types,
// parent/enum consistency and graph cycles require the graph reader.
SLANG_EXPORT bool validateSyntaxPayload(std::span<const byte> payload);
SLANG_EXPORT bool validateSyntaxFields(const SyntaxPayload& value);
SLANG_EXPORT std::vector<byte> encodeSyntax(const SyntaxPayload& value);
SLANG_EXPORT nonstd::expected<SyntaxPayload, std::string> decodeSyntax(
    std::span<const byte> payload, uint64_t maxItems = 1'000'000);

} // namespace slang::serialization::detail
