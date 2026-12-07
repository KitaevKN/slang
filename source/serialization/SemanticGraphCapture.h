// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SemanticCapture.h"
#include "SyntaxTreeCapture.h"

namespace slang::serialization::detail {

struct SemanticGraphRoots {
    std::span<const syntax::SyntaxNode* const> syntax;
    std::span<const SourceLocation> locations;
    std::span<const SourceLibrary* const> libraries;
};

// Drain a seeded semantic identity table, then encode its materialized closure
// with a common syntax/source/value graph. Bind builtins/providers and enqueue
// registration roots (including retained trees) before calling. The checkpoint
// must remain stable; failure invalidates the capture table and partial output.
// Registration records and checkpoint compatibility are the enclosing unit's
// responsibility, not inferred by replaying the frontend here.
SLANG_EXPORT nonstd::expected<CapturedSyntaxTrees, std::string> captureSemanticGraph(
    const ast::Compilation& compilation, const SourceManager& manager, ObjectTable& objects,
    std::span<const BuiltinReference> builtins, const SyntaxGraphLimits& limits = {},
    const SemanticGraphRoots& roots = {});

// Seed native registration roots into a fresh table with builtin/provider
// bindings and append their registration and definition index records. Remaining
// checkpoint state is separate; this is not complete unit validation.
SLANG_EXPORT nonstd::expected<CapturedSyntaxTrees, std::string> captureRegisteredGraph(
    const ast::Compilation& compilation, const SourceManager& manager, ObjectTable& objects,
    std::span<const BuiltinReference> builtins, const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
