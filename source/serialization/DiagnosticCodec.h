// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"
#include "TokenRecords.h"

#include "slang/diagnostics/Diagnostics.h"
#include "slang/util/Function.h"

namespace slang::ast {
class Type;
}

namespace slang::serialization::detail {

// Completed checkpoint stage, not diagnostic severity or subsystem.
enum class DiagnosticPhase : uint8_t { Syntax = 1, RegisteredUnit = 2 };

struct DiagnosticNode {
    DiagnosticPhase phase = DiagnosticPhase::Syntax;
    // Stable generated name, never a native subsystem / ordinal pair.
    std::string code;
    LocationId location;
    Reference symbol;
    // Reference arguments designate Type objects in the shared Object domain.
    using Arg = std::variant<std::string, int64_t, uint64_t, char, ValueId, Reference>;
    std::vector<Arg> args;
    std::vector<std::pair<LocationId, LocationId>> ranges;
    std::vector<uint64_t> notes;
    std::optional<uint64_t> coalesceCount;
};

struct DiagnosticGraph {
    // One-based indices, with unique value ownership of each diagnostic / note.
    std::vector<DiagnosticNode> nodes;
    std::vector<uint64_t> roots;
};

struct DiagnosticLimits {
    uint64_t maxNodes = 1'000'000;
    uint64_t maxEdges = 8'000'000;
    uint64_t maxTextBytes = uint64_t(1) << 30;
    size_t maxDepth = 1024;
};

struct DiagnosticCaptureContext {
    function_ref<nonstd::expected<LocationId, std::string>(SourceLocation)> location;
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> symbol;
    function_ref<nonstd::expected<Reference, std::string>(const ast::Type&)> type;
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> value;
    std::span<const BuiltinReference> builtins;
    DiagnosticPhase phase = DiagnosticPhase::Syntax;
};

struct DiagnosticRestoreContext {
    function_ref<nonstd::expected<SourceLocation, std::string>(LocationId)> location;
    function_ref<nonstd::expected<const ast::Symbol*, std::string>(const Reference&)> symbol;
    function_ref<nonstd::expected<const ast::Type*, std::string>(const Reference&)> type;
    function_ref<nonstd::expected<ConstantValue, std::string>(ValueId)> value;
    std::span<const BuiltinReference> builtins;
};

SLANG_EXPORT std::optional<DiagCode> findDiagnosticCode(std::string_view name);
SLANG_EXPORT nonstd::expected<DiagnosticGraph, std::string> captureDiagnostics(
    std::span<const Diagnostic> diagnostics, const DiagnosticCaptureContext& context,
    const DiagnosticLimits& limits = {});
SLANG_EXPORT nonstd::expected<void, std::string> validateDiagnostics(
    const DiagnosticGraph& graph, std::span<const BuiltinReference> builtins,
    const DiagnosticLimits& limits = {});
// Resolvers must check record existence and native target category. No semantic
// construction, formatting or constant evaluation is performed by this codec.
SLANG_EXPORT nonstd::expected<Diagnostics, std::string> restoreDiagnostics(
    const DiagnosticGraph& graph, const DiagnosticRestoreContext& context,
    const DiagnosticLimits& limits = {});

} // namespace slang::serialization::detail
