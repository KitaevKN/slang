// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DiagnosticRecords.h"

namespace slang::serialization::detail {
struct CompilationDiagnosticSnapshot {
    // Raw, uncoalesced diagnostics. Order within each code/location group is retained.
    Diagnostics diagnostics;
    uint64_t numErrors = 0;
    uint32_t typoCorrections = 0;
    bool diagsDisabled = false;
    bool sawFatalError = false;
};
struct CompilationDiagnosticPayload {
    DiagnosticGraph diagnostics;
    uint64_t numErrors = 0;
    uint32_t typoCorrections = 0;
    bool diagsDisabled = false;
    bool sawFatalError = false;
};
SLANG_EXPORT bool validateCompilationDiagnosticPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeCompilationDiagnostics(
    const CompilationDiagnosticPayload& value,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    std::span<const BuiltinReference> builtins, const DiagnosticLimits& limits = {});
SLANG_EXPORT nonstd::expected<CompilationDiagnosticPayload, std::string>
decodeCompilationDiagnostics(
    std::span<const byte> bytes,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    std::span<const BuiltinReference> builtins, const DiagnosticLimits& limits = {});
} // namespace slang::serialization::detail
