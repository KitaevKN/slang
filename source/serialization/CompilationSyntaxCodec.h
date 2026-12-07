// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "CompilationSyntaxRecords.h"
#include "CompilationSyntaxSnapshot.h"
#include "ScopeCodec.h"

namespace slang::serialization::detail {
struct CompilationSyntaxCaptureContext {
    ScopeCaptureContext scope;
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> syntax;
};
struct CompilationSyntaxRestoreContext {
    ScopeRestoreContext scope;
    function_ref<const syntax::SyntaxNode*(SyntaxId)> syntax;
};

SLANG_EXPORT nonstd::expected<CompilationSyntaxPayload, std::string> captureCompilationSyntax(
    const CompilationSyntaxSnapshot& snapshot, const CompilationSyntaxCaptureContext& context,
    uint64_t maxEntries = 8'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<CompilationSyntaxSnapshot, std::string> decodeCompilationSyntax(
    const ast::Compilation& compilation, const CompilationSyntaxPayload& value,
    const CompilationSyntaxRestoreContext& context, uint64_t maxEntries = 8'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
} // namespace slang::serialization::detail
