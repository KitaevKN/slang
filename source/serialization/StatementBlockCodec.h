// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "StatementBlockRecords.h"
#include "StatementBlockSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<StatementBlockPayload, std::string> captureStatementBlock(
    const ast::Compilation& compilation, const ast::StatementBlockSymbol& block,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Statement&)> statement,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<StatementBlockSnapshot, std::string> decodeStatementBlockSnapshot(
    const StatementBlockPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Statement*(const Reference&)> statement,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
