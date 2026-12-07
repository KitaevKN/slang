// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once
#include "PortRecords.h"
#include "PortSnapshot.h"
#include "SymbolCodec.h"
namespace slang::serialization::detail {
SLANG_EXPORT nonstd::expected<PortPayload, std::string> capturePort(
    const ast::Compilation& compilation, const ast::PortSymbol& port,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> expression,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<PortSnapshot, std::string> decodePortSnapshot(
    const PortPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> expression,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
} // namespace slang::serialization::detail
