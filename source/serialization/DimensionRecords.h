// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "TokenRecords.h"

namespace slang::serialization::detail {

struct DimensionPayload {
    enum class Storage : uint8_t { SyntaxField = 1, Owned = 2 };
    Storage storage = Storage::Owned;
    uint32_t field = 0;
    SyntaxId owner;
    std::vector<SyntaxId> elements;
    bool operator==(const DimensionPayload&) const = default;
};

SLANG_EXPORT bool validateDimensionPayload(std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeDimensionPayload(
    const DimensionPayload& value);
SLANG_EXPORT nonstd::expected<DimensionPayload, std::string> decodeDimensionPayload(
    std::span<const byte> payload, uint64_t maxElements = 1'000'000);

} // namespace slang::serialization::detail
