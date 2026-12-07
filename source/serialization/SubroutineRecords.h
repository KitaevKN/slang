// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct SubroutinePayload {
    SymbolPayload common;
    ObjectId declaredType;
    uint32_t lifetime = 0;
    uint32_t subroutineKind = 0;
    uint32_t visibility = 0;
    uint32_t flags = 0;
    uint32_t outOfBlockIndex = 0;
    std::optional<bool> hasOutputArguments;
    Reference returnVariable;
    Reference thisVariable;
    Reference body;
    Reference overrides;
    Reference prototype;
    std::vector<Reference> arguments;
    std::vector<Reference> blocks;
};

SLANG_EXPORT bool validateSubroutinePayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateSubroutineState(const SubroutinePayload& value,
                                          std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeSubroutinePayload(
    const SubroutinePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<SubroutinePayload, std::string> decodeSubroutinePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
