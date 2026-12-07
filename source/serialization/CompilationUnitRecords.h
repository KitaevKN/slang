// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

#include "slang/numeric/Time.h"

namespace slang::serialization::detail {

struct CompilationUnitPayload {
    using Range = std::pair<LocationId, LocationId>;
    SymbolPayload common;
    Reference library;
    std::optional<TimeScale> timeScale;
    std::optional<Range> unitsRange;
    std::optional<Range> precisionRange;
    bool usesTimeScale = false;
    bool anyMembers = false;
    bool operator==(const CompilationUnitPayload&) const = default;
};

SLANG_EXPORT bool validateCompilationUnitPayload(std::span<const byte> payload);
SLANG_EXPORT bool validateCompilationUnitState(const CompilationUnitPayload& value,
                                               std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeCompilationUnitPayload(
    const CompilationUnitPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<CompilationUnitPayload, std::string> decodeCompilationUnitPayload(
    std::span<const byte> payload, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
