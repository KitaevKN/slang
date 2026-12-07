// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxTreeSnapshot.h"

namespace slang::serialization::detail {

const Diagnostics& SyntaxTreeSnapshotAccess::diagnostics(const syntax::SyntaxTree& tree) {
    return tree.diagnosticsBuffer;
}

nonstd::expected<std::shared_ptr<syntax::SyntaxTree>, std::string> SyntaxTreeSnapshotAccess::
    restore(syntax::SyntaxNode* root, const SourceLibrary* library, SourceManager& manager,
            std::shared_ptr<BumpAllocator> alloc, Diagnostics diagnostics,
            parsing::ParserMetadata metadata, parsing::PreprocessorMetadata preprocessorMetadata,
            Bag options, bool isLibraryUnit) {
    if (!root || root->parent || !alloc)
        return nonstd::make_unexpected("invalid restored syntax tree root or allocator"s);
    auto tree = std::shared_ptr<syntax::SyntaxTree>(new syntax::SyntaxTree(
        root, library, manager, std::move(alloc), std::move(diagnostics), std::move(metadata),
        std::move(preprocessorMetadata), std::move(options)));
    tree->isLibraryUnit = isLibraryUnit;
    return tree;
}

} // namespace slang::serialization::detail
