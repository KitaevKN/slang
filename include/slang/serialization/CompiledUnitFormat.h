//------------------------------------------------------------------------------
//! @file CompiledUnitFormat.h
//! @brief Wire primitives for compiled units
//
// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
//------------------------------------------------------------------------------
#pragma once

#include <span>
#include <vector>

#include "slang/numeric/SVInt.h"

namespace slang::serialization {

/// Errors in the portable integer payload. Decoding does not throw on malformed input.
enum class IntegerDecodeError {
    None,
    Truncated,
    InvalidWidth,
    InvalidFlags,
    InvalidWordCount,
    NonzeroPadding,
    TrailingBytes
};

/// Encodes an SVInt payload using the SLCU v1 two-plane representation.
/// The result contains no typed-record header and is not a compiled unit image.
SLANG_EXPORT std::vector<byte> encodeInteger(const SVInt& value);

/// Validates an integer payload without allocating or constructing an SVInt.
SLANG_EXPORT IntegerDecodeError validateIntegerPayload(std::span<const byte> bytes,
                                                       bitwidth_t maxBits = 1 << 20);

/// Decodes exactly one integer payload. On failure, result is unchanged.
/// maxBits bounds the number of temporary digit entries allocated by the decoder.
SLANG_EXPORT IntegerDecodeError decodeInteger(std::span<const byte> bytes, SVInt& result,
                                              bitwidth_t maxBits = 1 << 20);

} // namespace slang::serialization
