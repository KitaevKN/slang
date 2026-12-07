// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionCodec.h"

namespace slang::serialization::detail {

struct ConversionExpressionPayload {
    ExpressionPayload common;
    uint32_t conversionKind = 0;
    bool isConstCast = false;
    Reference operand;
    LocationId implicitOpStart;
    LocationId implicitOpEnd;
};

SLANG_EXPORT bool validateConversionExpressionPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeConversionExpressionPayload(
    const ConversionExpressionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ConversionExpressionPayload, std::string>
decodeConversionExpressionPayload(std::span<const byte> bytes,
                                  std::span<const BuiltinReference> builtins = {},
                                  uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
