// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "MethodPrototypeRecords.h"
#include "MethodPrototypeSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<MethodPrototypePayload, std::string> captureMethodPrototype(
    const ast::Compilation& compilation, const ast::MethodPrototypeSymbol& prototype,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<MethodPrototypeSnapshot, std::string> decodeMethodPrototypeSnapshot(
    const MethodPrototypePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
