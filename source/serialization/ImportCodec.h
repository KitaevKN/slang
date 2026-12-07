// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ImportRecords.h"
#include "ImportSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<ImportPayload, std::string> captureImport(
    const ast::Compilation& compilation, const ast::Symbol& symbol,
    const SymbolCaptureContext& context, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000, uint64_t maxTextBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<ImportSnapshot, std::string> decodeImportSnapshot(
    const ImportPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxTextBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<ast::Symbol*, std::string> restoreImport(
    ast::Compilation& compilation, const ImportPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxTextBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
