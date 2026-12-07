// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ScopeRecords.h"
#include "SymbolRecords.h"

#include "slang/numeric/Time.h"

namespace slang::serialization::detail {
struct PackagePayload {
    SymbolPayload common;
    Reference defaultNetType;
    uint32_t lifetime = 0;
    std::optional<TimeScale> timeScale;
    bool hasExportAll = false;
    bool usesTimeScale = false;
    struct Exports {
        std::vector<SyntaxId> declarations;
        std::optional<std::vector<ScopePayload::Name>> explicitSymbols;
        std::optional<std::vector<ScopePayload::Name>> wildcardPackages;
        bool resolved = false;
    };
    std::optional<Exports> exports;
};
SLANG_EXPORT bool validatePackagePayload(std::span<const byte> bytes);
SLANG_EXPORT bool validatePackageState(const PackagePayload& value,
                                       std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodePackagePayload(
    const PackagePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<PackagePayload, std::string> decodePackagePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);
} // namespace slang::serialization::detail
