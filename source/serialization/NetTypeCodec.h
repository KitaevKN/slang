// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "NetTypeRecords.h"
#include "NetTypeSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<NetTypePayload, std::string> captureNetType(
    const ast::Compilation& compilation, const ast::NetType& type,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
// Decode without semantic lookup. Allocate or fix up using NetTypeSnapshotAccess,
// register the embedded declaredType identity, then apply its separate record.
SLANG_EXPORT nonstd::expected<NetTypeSnapshot, std::string> decodeNetTypeSnapshot(
    const NetTypePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
