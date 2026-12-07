// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct MethodPrototypePayload {
    SymbolPayload common;
    ObjectId declaredType;
    uint32_t subroutineKind = 0;
    uint32_t visibility = 0;
    uint32_t flags = 0;
    bool subroutineInitialized = false;
    bool needsMatchCheck = false;
    Reference subroutine;
    Reference overrides;
    std::vector<Reference> arguments;
    std::vector<Reference> externImplementations;
};

SLANG_EXPORT bool validateMethodPrototypePayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateMethodPrototypeState(const MethodPrototypePayload& value,
                                               std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeMethodPrototypePayload(
    const MethodPrototypePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<MethodPrototypePayload, std::string> decodeMethodPrototypePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
