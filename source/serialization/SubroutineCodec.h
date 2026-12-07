// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SubroutineRecords.h"
#include "SubroutineSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<SubroutinePayload, std::string> captureSubroutine(
    const ast::Compilation& compilation, const ast::SubroutineSymbol& subroutine,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Statement&)> statement,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

SLANG_EXPORT nonstd::expected<SubroutineSnapshot, std::string> decodeSubroutineSnapshot(
    const SubroutinePayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Statement*(const Reference&)> statement,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
