// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct NetPayload {
    SymbolPayload common;
    ObjectId declaredType;
    Reference netType;
    Reference delay;
    uint32_t expansionHint = 0;
    bool delayInitialized = false;
    bool isImplicit = false;
    std::vector<Reference> portBackrefs;
};

SLANG_EXPORT bool validateNetPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateNetState(const NetPayload& value,
                                   std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeNetPayload(
    const NetPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<NetPayload, std::string> decodeNetPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
