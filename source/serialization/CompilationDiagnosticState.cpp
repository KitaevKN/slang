// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationDiagnosticState.h"

#include "CompilationRegistrationSnapshot.h"
#include "RecordIO.h"

namespace slang::serialization::detail {
namespace {
struct Header {
    uint64_t errors;
    uint32_t corrections;
    uint32_t flags;
    std::span<const byte> diagnostics;
};
std::optional<Header> readHeader(std::span<const byte> bytes) {
    BinaryReader reader(bytes);
    Header result;
    uint64_t flags, corrections, length;
    if (!reader.read(result.errors, 8) || !reader.read(corrections, 4) || !reader.read(flags, 4) ||
        flags > 3 || !reader.read(length, 8) || !reader.readBytes(length, result.diagnostics) ||
        reader.remaining())
        return std::nullopt;
    result.flags = uint32_t(flags);
    result.corrections = uint32_t(corrections);
    return result;
}
bool registeredPhase(const DiagnosticGraph& graph) {
    if (!std::ranges::all_of(graph.nodes, [](const auto& node) {
            return node.phase == DiagnosticPhase::RegisteredUnit;
        }))
        return false;
    for (auto id : graph.roots) {
        if (!id || id > graph.nodes.size())
            return false;
        auto& root = graph.nodes[size_t(id - 1)];
        if (!root.location.value || root.symbol.tag == ReferenceTag::Null)
            return false;
    }
    return true;
}
} // namespace

nonstd::expected<CompilationDiagnosticSnapshot, std::string> CompilationRegistrationSnapshotAccess::
    captureDiagnostics(const ast::Compilation& compilation) {
    if (compilation.finalized || compilation.finalizing || compilation.activeCapture)
        return nonstd::make_unexpected("diagnostic capture requires a stable early checkpoint"s);
    CompilationDiagnosticSnapshot result;
    result.numErrors = compilation.numErrors;
    result.typoCorrections = compilation.typoCorrections;
    result.diagsDisabled = compilation.diagsDisabled;
    result.sawFatalError = compilation.sawFatalError;
    std::vector<const std::vector<Diagnostic>*> groups;
    for (auto& [key, diagnostics] : compilation.diagMap.map)
        groups.push_back(&diagnostics);
    std::ranges::sort(groups, {}, [](const auto* group) {
        auto& diag = group->front();
        return std::tuple{diag.code, diag.location.buffer().getId(), diag.location.offset()};
    });
    for (auto group : groups)
        for (auto& diag : *group)
            result.diagnostics.push_back(diag);
    return result;
}

nonstd::expected<void, std::string> CompilationRegistrationSnapshotAccess::restoreDiagnostics(
    ast::Compilation& compilation, const CompilationDiagnosticSnapshot& snapshot) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (compilation.isFrozen() || compilation.finalized || compilation.finalizing ||
        compilation.activeCapture || !compilation.diagMap.map.empty() || compilation.numErrors ||
        compilation.typoCorrections || compilation.diagsDisabled || compilation.sawFatalError ||
        compilation.cachedSemanticDiagnostics || compilation.cachedAllDiagnostics)
        return fail("diagnostic restore requires empty mutable early state");
    ast::ASTDiagMap diagnostics;
    uint64_t errors = 0;
    auto belongs = [&](const ast::Symbol* symbol) {
        if (!symbol)
            return false;
        auto scope = symbol->as_if<ast::Scope>();
        if (!scope)
            scope = symbol->getParentScope();
        return scope && &scope->getCompilation() == &compilation;
    };
    for (auto& diag : snapshot.diagnostics) {
        if (!diag.code.valid() || !diag.location || !belongs(diag.symbol))
            return fail("invalid receiving compilation diagnostic");
        std::vector<const Diagnostic*> pending{&diag};
        while (!pending.empty()) {
            auto current = pending.back();
            pending.pop_back();
            if (current->symbol) {
                auto scope = current->symbol->as_if<ast::Scope>();
                if (!scope)
                    scope = current->symbol->getParentScope();
                if (scope && &scope->getCompilation() != &compilation)
                    return fail("foreign compilation diagnostic note symbol");
            }
            for (auto& note : current->notes)
                pending.push_back(&note);
        }
        bool isNew;
        diagnostics.add(diag, isNew);
        if (isNew && diag.isError())
            errors++;
    }
    if (errors != snapshot.numErrors)
        return fail("compilation diagnostic error count mismatch");
    compilation.diagMap = std::move(diagnostics);
    compilation.numErrors = size_t(errors);
    compilation.typoCorrections = snapshot.typoCorrections;
    compilation.diagsDisabled = snapshot.diagsDisabled;
    compilation.sawFatalError = snapshot.sawFatalError;
    return {};
}

bool validateCompilationDiagnosticPayload(std::span<const byte> bytes) {
    auto header = readHeader(bytes);
    return header && validateDiagnosticPayload(header->diagnostics);
}

nonstd::expected<std::vector<byte>, std::string> encodeCompilationDiagnostics(
    const CompilationDiagnosticPayload& value,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    std::span<const BuiltinReference> builtins, const DiagnosticLimits& limits) {
    if (!registeredPhase(value.diagnostics))
        return nonstd::make_unexpected("invalid compilation diagnostic phase"s);
    auto payload = encodeDiagnostics(value.diagnostics, internString, builtins, limits);
    if (!payload)
        return nonstd::make_unexpected(payload.error());
    std::vector<byte> bytes;
    appendInteger(bytes, value.numErrors, 8);
    appendInteger(bytes, value.typoCorrections, 4);
    appendInteger(bytes, uint32_t(value.diagsDisabled) | (uint32_t(value.sawFatalError) << 1), 4);
    appendInteger(bytes, payload->size(), 8);
    bytes.insert(bytes.end(), payload->begin(), payload->end());
    return bytes;
}

nonstd::expected<CompilationDiagnosticPayload, std::string> decodeCompilationDiagnostics(
    std::span<const byte> bytes,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    std::span<const BuiltinReference> builtins, const DiagnosticLimits& limits) {
    auto header = readHeader(bytes);
    if (!header || bytes.size() > limits.maxTextBytes)
        return nonstd::make_unexpected("invalid compilation diagnostic framing or limits"s);
    auto diagnostics = decodeDiagnostics(header->diagnostics, resolveString, builtins, limits);
    if (!diagnostics)
        return nonstd::make_unexpected(diagnostics.error());
    if (!registeredPhase(*diagnostics))
        return nonstd::make_unexpected("invalid compilation diagnostic phase"s);
    return CompilationDiagnosticPayload{std::move(*diagnostics), header->errors,
                                        header->corrections, (header->flags & 1) != 0,
                                        (header->flags & 2) != 0};
}
} // namespace slang::serialization::detail
