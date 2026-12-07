// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct StatementBlockPayload {
    SymbolPayload common;
    uint32_t blockKind = 0;
    uint32_t lifetime = 0;
    Reference statement;
    std::vector<Reference> blocks;
};

SLANG_EXPORT bool validateStatementBlockPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateStatementBlockState(const StatementBlockPayload& value,
                                              std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeStatementBlockPayload(
    const StatementBlockPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<StatementBlockPayload, std::string> decodeStatementBlockPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
