// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"
#include <variant>

#include "slang/syntax/SyntaxFwd.h"
#include "slang/syntax/SyntaxNode.h"
#include "slang/util/FlatMap.h"

namespace slang::ast {
class Symbol;
class DeclaredType;
class Expression;
class Statement;
class TimingControl;
class Pattern;
class Constraint;
class AssertionExpr;
class SystemSubroutine;
struct EnumDeclaration;
} // namespace slang::ast
namespace slang::syntax {
class SyntaxTree;
}

namespace slang::serialization::detail {

// Capture-only identities, never serialized as addresses. Types use the Symbol
// alternative; scopes use their owning Symbol. A typed discriminator separates
// subobjects that happen to have the same address. Category membership does not
// imply that a concrete kind has a registered wire codec.
using NativeObject =
    std::variant<const ast::Symbol*, const ast::DeclaredType*, const ast::Expression*,
                 const ast::Statement*, const ast::TimingControl*, const ast::Pattern*,
                 const ast::Constraint*, const ast::AssertionExpr*, const syntax::SyntaxTree*,
                 const syntax::SyntaxList<syntax::VariableDimensionSyntax>*,
                 const ast::SystemSubroutine*, const ast::EnumDeclaration*>;

class SLANG_EXPORT ObjectTable {
public:
    explicit ObjectTable(uint64_t maxIdentities = 1'000'000,
                         std::span<const BuiltinReference> builtins = {});

    // Register canonical builtin / provider identities before their first use.
    // Existing local IDs cannot be replaced after records have referred to them.
    nonstd::expected<void, std::string> bind(NativeObject object, Reference reference);

    // First encounter assigns the next one-based local ID and enqueues the object.
    // Null pointers produce a NULL reference without consuming an identity.
    nonstd::expected<Reference, std::string> reference(NativeObject object);

    // Copy an item before visiting its edges: discovering an edge may grow the
    // queue. Traversing IDs in order gives iterative, cycle-safe discovery.
    std::optional<NativeObject> getObject(ObjectId id) const;
    size_t size() const { return objects.size(); }
    size_t getIdentityCount() const { return references.size(); }

private:
    uint64_t maxIdentities;
    std::vector<BuiltinReference> builtins;
    std::vector<NativeObject> objects;
    flat_hash_map<NativeObject, Reference, std::hash<NativeObject>> references;
    flat_hash_map<std::pair<uint8_t, uint64_t>, NativeObject> nonlocalObjects;
};

} // namespace slang::serialization::detail
