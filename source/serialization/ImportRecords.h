// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct ImportPayload {
    SymbolPayload common;
    StringId packageName;
    StringId importName;
    bool initialized = false;
    Reference package;
    Reference imported;
};

SLANG_EXPORT bool validateImportPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateImportState(const ImportPayload& value,
                                      std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeImportPayload(
    const ImportPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ImportPayload, std::string> decodeImportPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
