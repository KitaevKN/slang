// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SyntaxTreeSnapshot.h"
#include "Test.h"

#include "slang/diagnostics/ParserDiags.h"
#include "slang/parsing/Parser.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;
using namespace slang::syntax;

TEST_CASE("Ready syntax trees retain shared arenas and supplied metadata", "[slcu]") {
    SourceManager source;
    SourceLibrary library;
    auto buffer = source.assignText("restored.sv", "identifier", {}, &library);
    auto alloc = std::make_shared<BumpAllocator>();
    std::weak_ptr<BumpAllocator> owner = alloc;
    Token token(*alloc, TokenKind::Identifier, {}, buffer.data.substr(0, 10),
                SourceLocation(buffer.id, 0));
    auto first = alloc->emplace<IdentifierNameSyntax>(token);
    auto second = alloc->emplace<IdentifierNameSyntax>(token);
    ParserMetadata metadata;
    // Deliberately supplied state cannot be recovered by traversing these roots.
    metadata.hasDefparams = true;
    metadata.hasBindDirectives = true;
    metadata.refs = {first, second};
    PreprocessorMetadata preprocessor;
    preprocessor.sourceBufferIds = {buffer.id, buffer.id};
    Diagnostics diagnostics;
    diagnostics.add(diag::ExpectedIdentifier, SourceLocation(buffer.id, 3));
    ParserOptions options;
    options.maxRecursionDepth = 73;
    auto tree = SyntaxTreeSnapshotAccess::restore(first, &library, source, alloc,
                                                  std::move(diagnostics), metadata, preprocessor,
                                                  Bag(options), true);
    REQUIRE(tree);
    auto other = SyntaxTreeSnapshotAccess::restore(second, &library, source, alloc, {}, metadata,
                                                   preprocessor, {}, false);
    REQUIRE(other);
    CHECK(&(*tree)->allocator() == &(*other)->allocator());
    CHECK((*tree)->getSourceLibrary() == &library);
    CHECK((*tree)->isLibraryUnit);
    CHECK_FALSE((*other)->isLibraryUnit);
    CHECK((*tree)->getMetadata().hasDefparams);
    CHECK((*tree)->getMetadata().hasBindDirectives);
    CHECK((*tree)->getMetadata().refs == metadata.refs);
    CHECK((*tree)->getSourceBufferIds().size() == 2);
    REQUIRE((*tree)->options().get<ParserOptions>());
    CHECK((*tree)->options().get<ParserOptions>()->maxRecursionDepth == 73);
    REQUIRE((*tree)->diagnostics().size() == 1);
    CHECK((*tree)->diagnostics()[0].code == diag::ExpectedIdentifier);
    CHECK((*tree)->diagnostics()[0].location == SourceLocation(buffer.id, 3));
    CHECK((*tree)->root().parent == nullptr);
    alloc.reset();
    tree->reset();
    CHECK_FALSE(owner.expired());
    CHECK((*other)->root().toString() == "identifier");
    CHECK((*other)->getMetadata().refs[0]->toString() == "identifier");
    CHECK((*other)->allocator().emplace<uint64_t>(42) != nullptr);
    other->reset();
    CHECK(owner.expired());
}

TEST_CASE("Ready syntax tree rejects invalid root and allocator", "[slcu]") {
    SourceManager source;
    auto alloc = std::make_shared<BumpAllocator>();
    auto root = alloc->emplace<IdentifierNameSyntax>(Token{});
    CHECK_FALSE(
        SyntaxTreeSnapshotAccess::restore(nullptr, nullptr, source, alloc, {}, {}, {}, {}, false));
    CHECK_FALSE(
        SyntaxTreeSnapshotAccess::restore(root, nullptr, source, {}, {}, {}, {}, {}, false));
    root->parent = root;
    CHECK_FALSE(
        SyntaxTreeSnapshotAccess::restore(root, nullptr, source, alloc, {}, {}, {}, {}, false));
}
