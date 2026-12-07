// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ObjectTable.h"

namespace slang::ast {
class Compilation;
}

namespace slang::serialization::detail {

// Maps only the pinned native registry, never user callbacks. The receiving
// Compilation retains the lifetime and implementation of each callable.
class SLANG_EXPORT BuiltinSubroutines {
public:
    static nonstd::expected<BuiltinSubroutines, std::string> create(
        const ast::Compilation& compilation);
    std::span<const BuiltinReference> getCodes() const { return codes; }
    const ast::SystemSubroutine* resolve(const Reference& reference) const;
    std::optional<Reference> find(const ast::SystemSubroutine& subroutine) const;
    // As with symbol bindings, discard the capture table after any failure.
    nonstd::expected<void, std::string> bind(ObjectTable& table) const;

private:
    std::vector<BuiltinReference> codes;
    flat_hash_map<uint64_t, const ast::SystemSubroutine*> subroutines;
    flat_hash_map<const ast::SystemSubroutine*, uint64_t> identities;
};

} // namespace slang::serialization::detail
