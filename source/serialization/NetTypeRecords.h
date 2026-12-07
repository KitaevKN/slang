// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct NetTypePayload {
    SymbolPayload common;
    ObjectId declaredType;
    Reference resolver;
    Reference aliasTarget;
    bool resolverInitialized = false;
    bool aliasInitialized = false;
};

SLANG_EXPORT bool validateNetTypePayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateNetTypeState(const NetTypePayload& value,
                                       std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeNetTypePayload(
    const NetTypePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<NetTypePayload, std::string> decodeNetTypePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
