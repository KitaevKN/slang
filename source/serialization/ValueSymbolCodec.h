// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolCodec.h"

#include "slang/ast/symbols/ValueSymbol.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<std::vector<Reference>, std::string> captureValuePortBackrefs(
    const ast::ValueSymbol& value,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> symbol,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000);

// Apply backreferences after scope and port objects exist; validates all targets
// before calling the existing native list insertion operation in reverse order.
SLANG_EXPORT nonstd::expected<void, std::string> restoreValuePortBackrefs(
    ast::Compilation& compilation, ast::ValueSymbol& value, std::span<const Reference> refs,
    function_ref<const ast::Symbol*(const Reference&)> symbol,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
