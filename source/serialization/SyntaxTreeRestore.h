// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SyntaxGraphCodec.h"
#include "ValueGraph.h"

#include "slang/syntax/SyntaxTree.h"

namespace slang::ast {
class Compilation;
}

namespace slang::serialization::detail {

// Receiving shared source/syntax/value storage and addressable ready trees. Wire
// identities remain available for subsequent semantic fixups. No image bytes or
// producer storage are borrowed. Libraries are retained by the Compilation.
class SLANG_EXPORT RestoredSyntaxTrees {
public:
    static nonstd::expected<RestoredSyntaxTrees, std::string> restore(
        ast::Compilation& compilation, SourceManager& manager, const RecordTableView& view,
        const SyntaxGraphLimits& limits = {});

    nonstd::expected<std::string_view, std::string> getString(StringId id) const;
    nonstd::expected<SourceLocation, std::string> getLocation(LocationId id) const;
    syntax::SyntaxNode* getSyntax(SyntaxId id) const;
    std::optional<parsing::Token> getToken(TokenId id) const;
    std::optional<SourceBuffer> getSource(SourceId id) const;
    const SourceLibrary* getLibrary(LibraryId id) const;
    const ConstantValue* getValue(ValueId id) const {
        auto it = values.find(id.value);
        return it == values.end() ? nullptr : it->second;
    }
    std::shared_ptr<syntax::SyntaxTree> getTree(ObjectId id) const;
    const std::shared_ptr<BumpAllocator>& getArena() const { return arena; }

private:
    RestoredSyntaxTrees() = default;
    SourceManager* manager = nullptr;
    DecodedSyntaxGraph decoded;
    RestoredSyntaxGraph native;
    flat_hash_map<uint64_t, const ConstantValue*> values;
    std::vector<const SourceLibrary*> libraries;
    std::shared_ptr<BumpAllocator> arena;
    flat_hash_map<uint64_t, std::shared_ptr<syntax::SyntaxTree>> trees;
};

} // namespace slang::serialization::detail
