// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "MetadataRecords.h"

namespace slang::serialization::detail {

struct TreeMetadataPayload {
    SyntaxId root;
    LibraryId library;
    bool isLibraryUnit = false;
    ParserMetadataPayload parser;
};

// Preprocessor metadata is a separate service record in PREPROCESSOR, preserving
// the section roles specified by wire v1. This is not the unit state descriptor.
SLANG_EXPORT bool validateTreeMetadataPayload(std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeTreeMetadata(
    const TreeMetadataPayload& value);
SLANG_EXPORT nonstd::expected<TreeMetadataPayload, std::string> decodeTreeMetadata(
    std::span<const byte> payload, uint64_t maxItems = 1'000'000);

} // namespace slang::serialization::detail
