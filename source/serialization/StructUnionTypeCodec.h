// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "StructUnionTypeRecords.h"
#include "StructUnionTypeSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<StructUnionTypePayload, std::string> captureStructUnionType(
    const ast::Compilation& compilation, const ast::Type& type, const SymbolCaptureContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<StructUnionTypeSnapshot, std::string> decodeStructUnionTypeSnapshot(
    const StructUnionTypePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
