// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ParserMetadataCodec.h"
#include "PreprocessorMetadataCodec.h"

namespace slang::serialization::detail {

// Nested tree metadata payloads. Graph references are checked separately before
// restoration; these validators only check framing, codes and required IDs.
SLANG_EXPORT bool validateParserMetadataPayload(std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeParserMetadata(
    const ParserMetadataPayload& value);
SLANG_EXPORT nonstd::expected<ParserMetadataPayload, std::string> decodeParserMetadata(
    std::span<const byte> payload, uint64_t maxItems = 1'000'000);

SLANG_EXPORT bool validatePreprocessorMetadataPayload(std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodePreprocessorMetadata(
    const PreprocessorMetadataPayload& value,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString);
SLANG_EXPORT nonstd::expected<PreprocessorMetadataPayload, std::string> decodePreprocessorMetadata(
    std::span<const byte> payload,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    uint64_t maxItems = 1'000'000, uint64_t maxBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
