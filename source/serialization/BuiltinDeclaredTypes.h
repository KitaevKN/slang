// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "BuiltinSymbols.h"

namespace slang::serialization::detail {

// Borrows embedded DeclaredTypes from a checked builtin symbol catalogue. These
// objects remain owned by the receiving Compilation and are never cloned locally.
class SLANG_EXPORT BuiltinDeclaredTypes {
public:
    static nonstd::expected<BuiltinDeclaredTypes, std::string> create(
        const BuiltinSymbols& symbols);
    std::span<const BuiltinReference> getCodes() const { return codes; }
    const ast::DeclaredType* resolve(const Reference& reference) const;
    std::optional<Reference> find(const ast::DeclaredType& type) const;
    // Merge these codes with other trusted catalogues before constructing the table.
    // Discard the capture table after any failed binding.
    nonstd::expected<void, std::string> bind(ObjectTable& table) const;

private:
    std::vector<BuiltinReference> codes;
    flat_hash_map<uint64_t, const ast::DeclaredType*> types;
    flat_hash_map<const ast::DeclaredType*, uint64_t> identities;
};

} // namespace slang::serialization::detail
