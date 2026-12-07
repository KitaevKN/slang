// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "slang/syntax/SyntaxTree.h"

namespace slang::serialization::detail {

struct SLANG_EXPORT SyntaxTreeSnapshotAccess {
    static const Diagnostics& diagnostics(const syntax::SyntaxTree& tree);
    // All nodes, metadata references and diagnostics must already be validated
    // and remapped into the receiving source manager and shared allocator.
    // The manager and canonical source library must outlive the resulting trees.
    static nonstd::expected<std::shared_ptr<syntax::SyntaxTree>, std::string> restore(
        syntax::SyntaxNode* root, const SourceLibrary* library, SourceManager& manager,
        std::shared_ptr<BumpAllocator> alloc, Diagnostics diagnostics,
        parsing::ParserMetadata metadata, parsing::PreprocessorMetadata preprocessorMetadata,
        Bag options, bool isLibraryUnit);
};

} // namespace slang::serialization::detail
