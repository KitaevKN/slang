// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"

namespace slang::serialization::detail {

struct ScopePayload {
    struct Member {
        Reference symbol;
        uint32_t index = 0;
        bool operator==(const Member&) const = default;
    };
    struct Name {
        StringId name;
        Reference symbol;
        bool operator==(const Name&) const = default;
    };
    Reference owner;
    // Bits: needsElaboration, needsPrepass, isUncacheable, hasModportExports,
    // hasImports, hasForceElaborated. The last bit requires hasImports.
    uint32_t flags = 0;
    std::vector<Member> members;
    std::vector<Name> names;
    std::vector<Reference> imports;
    std::vector<Name> importedNames;
    bool operator==(const ScopePayload&) const = default;
};

// Per-symbol service state, including symbols absent from their parent's members.
struct SymbolScopePayload {
    ObjectId owner;
    Reference parent;
    uint32_t index = 0;
    bool operator==(const SymbolScopePayload&) const = default;
};

SLANG_EXPORT bool validateSymbolScopePayload(std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeSymbolScopePayload(
    const SymbolScopePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<SymbolScopePayload, std::string> decodeSymbolScopePayload(
    std::span<const byte> payload, std::span<const BuiltinReference> builtins = {});

struct SymbolScopeRecordGroup {
    ObjectId owner;
    size_t symbolRecord;
    size_t attachmentRecord;
    SymbolScopePayload state;
};

// Whole local-symbol attachment coverage and scope membership consistency.
// Builtin / external referent kinds and cross-provider ancestry also require native
// resolver validation. Other symbol edges are outside this pass.
SLANG_EXPORT nonstd::expected<std::vector<SymbolScopeRecordGroup>, std::string> indexSymbolScopes(
    const RecordTableView& view, std::span<const BuiltinReference> builtins = {},
    uint64_t maxSymbols = 1'000'000, uint64_t maxEntries = 8'000'000, uint64_t maxDepth = 1024);

// Service record keyed by owner reference, not an independently allocated scope.
// Cross-record validation must reject duplicate states for one scope owner.
SLANG_EXPORT bool validateScopePayload(std::span<const byte> payload);
SLANG_EXPORT bool validateScopeState(const ScopePayload& value,
                                     std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeScopePayload(
    const ScopePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ScopePayload, std::string> decodeScopePayload(
    std::span<const byte> payload, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
