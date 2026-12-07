// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "EnumTypeRecords.h"
#include "EnumTypeSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<EnumTypePayload, std::string> captureEnumType(
    const ast::Compilation& compilation, const ast::EnumType& type,
    const SymbolCaptureContext& context, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<EnumTypeSnapshot, std::string> decodeEnumTypeSnapshot(
    const EnumTypePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
