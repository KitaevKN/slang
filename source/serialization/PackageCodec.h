// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "PackageRecords.h"
#include "PackageSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {
SLANG_EXPORT nonstd::expected<PackagePayload, std::string> capturePackage(
    const ast::Compilation& compilation, const ast::PackageSymbol& package,
    const SymbolCaptureContext& context, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000, uint64_t maxTextBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<PackageSnapshot, std::string> decodePackageSnapshot(
    const PackagePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxTextBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<ast::PackageSymbol*, std::string> restorePackage(
    ast::Compilation& compilation, const PackagePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxTextBytes = uint64_t(1) << 30);
} // namespace slang::serialization::detail
