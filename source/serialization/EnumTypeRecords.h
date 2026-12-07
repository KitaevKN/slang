// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct EnumTypePayload {
    SymbolPayload common;
    Reference canonical;
    Reference baseType;
    uint32_t systemId = 0;
    uint32_t bitWidth = 0;
    uint32_t flags = 0;
};

SLANG_EXPORT bool validateEnumTypePayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateEnumTypeState(const EnumTypePayload& value,
                                        std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeEnumTypePayload(
    const EnumTypePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<EnumTypePayload, std::string> decodeEnumTypePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
