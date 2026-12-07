// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DiagnosticCodec.h"

namespace slang::serialization::detail {

// Framing only: referenced objects and builtin catalogue are checked on decode.
SLANG_EXPORT bool validateDiagnosticPayload(std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeDiagnostics(
    const DiagnosticGraph& graph,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    std::span<const BuiltinReference> builtins, const DiagnosticLimits& limits = {});
SLANG_EXPORT nonstd::expected<DiagnosticGraph, std::string> decodeDiagnostics(
    std::span<const byte> payload,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    std::span<const BuiltinReference> builtins, const DiagnosticLimits& limits = {});

} // namespace slang::serialization::detail
