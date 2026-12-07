// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SemanticRestore.h"
#include "SyntaxTreeRestore.h"

namespace slang::serialization::detail {

struct NonlocalRestoreContext {
    function_ref<const ast::Symbol*(const Reference&)> symbol;
    function_ref<const ast::DeclaredType*(const Reference&)> declaredType;
    std::span<const BuiltinReference> builtins;
    function_ref<const ast::EnumDeclaration*(const Reference&)> enumDeclaration = nullptr;
};

// Restore the currently supported materialized graph and its native registration
// into an empty Compilation. This internal operation does not establish complete
// RegisteredUnit compatibility or restore the remaining checkpoint tables.
// On failure discard the receiving attempt. On success Compilation retains all
// runtime storage; neither the image nor temporary reader state need survive.
SLANG_EXPORT nonstd::expected<void, std::string> restoreRegisteredGraph(
    ast::Compilation& compilation, SourceManager& manager, const RecordTableView& view,
    const NonlocalRestoreContext& nonlocal, const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
