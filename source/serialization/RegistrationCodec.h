// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "CompilationRegistrationSnapshot.h"
#include "RegistrationRecords.h"
#include "ScopeCodec.h"

namespace slang::serialization::detail {

struct RegistrationCaptureContext {
    ScopeCaptureContext scope;
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> syntax;
    function_ref<nonstd::expected<Reference, std::string>(const syntax::SyntaxTree&)> tree;
    function_ref<nonstd::expected<Reference, std::string>(const SourceLibrary&)> library;
};

struct RegistrationRestoreContext {
    ScopeRestoreContext scope;
    function_ref<const syntax::SyntaxNode*(SyntaxId)> syntax;
    function_ref<std::shared_ptr<syntax::SyntaxTree>(ObjectId)> tree;
    function_ref<const SourceLibrary*(LibraryId)> library;
};

SLANG_EXPORT nonstd::expected<RegistrationPayload, std::string> captureRegistration(
    const ast::Compilation& compilation, const RegistrationCaptureContext& context,
    uint64_t maxEntries = 8'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

// Resolves into receiving objects without publishing root members or registries.
// Apply via CompilationRegistrationSnapshotAccess after other graph fixups.
SLANG_EXPORT nonstd::expected<CompilationRegistrationSnapshot, std::string>
decodeRegistrationSnapshot(const ast::Compilation& compilation, const RegistrationPayload& value,
                           const RegistrationRestoreContext& context,
                           uint64_t maxEntries = 8'000'000,
                           uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
