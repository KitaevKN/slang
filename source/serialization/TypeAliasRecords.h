// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct TypeAliasPayload {
    SymbolPayload common;
    ObjectId targetType;
    Reference canonical;
    Reference firstForward;
    uint32_t visibility = 0;
    bool declaredInterfaceBased = false;
};

SLANG_EXPORT bool validateTypeAliasPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateTypeAliasState(const TypeAliasPayload& value,
                                         std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeTypeAliasPayload(
    const TypeAliasPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<TypeAliasPayload, std::string> decodeTypeAliasPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
