// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "NetRecords.h"
#include "NetSnapshot.h"
#include "ValueSymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<NetPayload, std::string> captureNet(
    const ast::Compilation& compilation, const ast::NetSymbol& net,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    function_ref<nonstd::expected<Reference, std::string>(const ast::TimingControl&)> timing,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<NetSnapshot, std::string> decodeNetSnapshot(
    const NetPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::TimingControl*(const Reference&)> timing,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
