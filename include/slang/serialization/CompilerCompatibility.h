// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <optional>
#include <string_view>

#include "slang/serialization/CompiledUnitContainer.h"

namespace slang::serialization {

/// Diagnostic build provenance, separate from semantic compatibility.
struct CompilerBuildProvenance {
    /// Empty when no Git revision was available during the build.
    std::string_view revision;
    /// Unknown when Git worktree status was unavailable.
    std::optional<bool> dirty;
};

/// The content-based SLCU compatibility fingerprint embedded in this library.
/// Its storage has static lifetime. No repository or source files are read at runtime.
SLANG_EXPORT const Digest& getCompilerFingerprint();

/// Returns build provenance with strings of static lifetime.
SLANG_EXPORT CompilerBuildProvenance getCompilerBuildProvenance();

} // namespace slang::serialization
