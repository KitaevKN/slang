// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationUnitCodec.h"

namespace slang::serialization::detail {

nonstd::expected<CompilationUnitPayload, std::string> captureCompilationUnit(
    const ast::Compilation& compilation, const ast::CompilationUnitSymbol& unit,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const SourceLibrary&)> internLibrary,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (unit.name.size() > maxNameBytes || compilation.getAttributes(unit).size() > maxAttributes)
        return nonstd::make_unexpected("compilation unit exceeds resource limit"s);
    auto common = captureSymbolPayload(SymbolSnapshotAccess::capture(compilation, unit), context,
                                       maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto library = internLibrary(unit.sourceLibrary);
    if (!library)
        return nonstd::make_unexpected(library.error());
    auto snapshot = CompilationUnitSnapshotAccess::capture(unit);
    CompilationUnitPayload result;
    result.common = std::move(*common);
    result.library = *library;
    result.timeScale = snapshot.timeScale;
    result.usesTimeScale = snapshot.usesTimeScale;
    result.anyMembers = snapshot.anyMembers;
    auto captureRange = [&](const std::optional<SourceRange>& range,
                            std::optional<CompilationUnitPayload::Range>& output)
        -> nonstd::expected<void, std::string> {
        if (!range)
            return {};
        auto start = context.location(range->start());
        if (!start)
            return nonstd::make_unexpected(start.error());
        auto end = context.location(range->end());
        if (!end)
            return nonstd::make_unexpected(end.error());
        output = {*start, *end};
        return {};
    };
    if (auto status = captureRange(snapshot.unitsRange, result.unitsRange); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = captureRange(snapshot.precisionRange, result.precisionRange); !status)
        return nonstd::make_unexpected(status.error());
    if (!validateCompilationUnitState(result, builtins))
        return nonstd::make_unexpected("invalid compilation unit references"s);
    return result;
}

namespace {
nonstd::expected<ast::CompilationUnitSymbol*, std::string> restoreCompilationUnitImpl(
    ast::Compilation& compilation, ast::CompilationUnitSymbol* target,
    const CompilationUnitPayload& value, const SymbolRestoreContext& context,
    function_ref<const SourceLibrary*(const Reference&)> resolveLibrary,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (value.common.attributes.size() > maxAttributes ||
        !validateCompilationUnitState(value, builtins))
        return nonstd::make_unexpected("invalid compilation unit state or attribute limit"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto library = resolveLibrary(value.library);
    if (!library)
        return nonstd::make_unexpected("missing compilation unit library"s);
    CompilationUnitSnapshot snapshot;
    snapshot.timeScale = value.timeScale;
    snapshot.usesTimeScale = value.usesTimeScale;
    snapshot.anyMembers = value.anyMembers;
    snapshot.syntax = common->syntax;
    auto restoreRange =
        [&](const std::optional<CompilationUnitPayload::Range>& range,
            std::optional<SourceRange>& output) -> nonstd::expected<void, std::string> {
        if (!range)
            return {};
        auto start = context.location(range->first);
        if (!start)
            return nonstd::make_unexpected(start.error());
        auto end = context.location(range->second);
        if (!end)
            return nonstd::make_unexpected(end.error());
        output = SourceRange(*start, *end);
        return {};
    };
    if (auto status = restoreRange(value.unitsRange, snapshot.unitsRange); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = restoreRange(value.precisionRange, snapshot.precisionRange); !status)
        return nonstd::make_unexpected(status.error());
    nonstd::expected<ast::CompilationUnitSymbol*, std::string> unit = target;
    if (target) {
        if (&target->sourceLibrary != library)
            return nonstd::make_unexpected("compilation unit library identity mismatch"s);
        auto status = CompilationUnitSnapshotAccess::restore(compilation, *target, snapshot);
        if (!status)
            return nonstd::make_unexpected(status.error());
    }
    else
        unit = CompilationUnitSnapshotAccess::restore(compilation, *library, snapshot);
    if (!unit)
        return nonstd::make_unexpected(unit.error());
    if (auto status = SymbolSnapshotAccess::restore(compilation, **unit, *common); !status)
        return nonstd::make_unexpected(status.error());
    return *unit;
}

} // namespace

nonstd::expected<ast::CompilationUnitSymbol*, std::string> restoreCompilationUnit(
    ast::Compilation& compilation, const CompilationUnitPayload& value,
    const SymbolRestoreContext& context,
    function_ref<const SourceLibrary*(const Reference&)> resolveLibrary,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    return restoreCompilationUnitImpl(compilation, nullptr, value, context, resolveLibrary,
                                      builtins, maxAttributes, maxNameBytes);
}

nonstd::expected<void, std::string> restoreCompilationUnit(
    ast::Compilation& compilation, ast::CompilationUnitSymbol& target,
    const CompilationUnitPayload& value, const SymbolRestoreContext& context,
    function_ref<const SourceLibrary*(const Reference&)> resolveLibrary,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    auto restored = restoreCompilationUnitImpl(compilation, &target, value, context, resolveLibrary,
                                               builtins, maxAttributes, maxNameBytes);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    return {};
}

} // namespace slang::serialization::detail
