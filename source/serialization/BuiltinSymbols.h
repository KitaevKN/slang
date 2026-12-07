// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ObjectTable.h"

namespace slang::ast {
class Compilation;
}

namespace slang::serialization::detail {

// Borrows the receiving Compilation's canonical symbols. This fixed catalogue
// covers root/std, top-level std declarations, primitive types, net types, gates
// and their checked ports. Deeper std objects and system subroutines need
// additional checked selectors.
class SLANG_EXPORT BuiltinSymbols {
public:
    static nonstd::expected<BuiltinSymbols, std::string> create(
        const ast::Compilation& compilation);
    std::span<const BuiltinReference> getCodes() const { return codes; }
    const ast::Symbol* resolve(const Reference& reference) const;
    std::optional<Reference> find(const ast::Symbol& symbol) const;
    // On failure the table can contain a prefix of bindings; discard that capture.
    nonstd::expected<void, std::string> bind(ObjectTable& table) const;

private:
    std::vector<BuiltinReference> codes;
    flat_hash_map<uint64_t, const ast::Symbol*> symbols;
    flat_hash_map<const ast::Symbol*, uint64_t> identities;
};

} // namespace slang::serialization::detail
