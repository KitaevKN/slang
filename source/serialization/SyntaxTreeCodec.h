// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DiagnosticRecords.h"
#include "MetadataRecords.h"
#include "SourceGraphCodec.h"
#include "SyntaxGraph.h"
#include "SyntaxOptions.h"
#include "SyntaxTreeRecords.h"

#include "slang/syntax/SyntaxTree.h"

namespace slang::serialization::detail {

struct SyntaxTreeStateView {
    SyntaxTreePayload tree;
    const ParserMetadataPayload& parser;
    const PreprocessorMetadataPayload& preprocessor;
    const SyntaxOptions& options;
    const DiagnosticGraph& diagnostics;
};

struct SyntaxTreeState {
    SyntaxTreePayload tree;
    ParserMetadataPayload parser;
    PreprocessorMetadataPayload preprocessor;
    SyntaxOptions options;
    DiagnosticGraph diagnostics;
    SyntaxTreeStateView view() const { return {tree, parser, preprocessor, options, diagnostics}; }
};

struct SyntaxTreeRestoreContext {
    SourceManager& manager;
    std::shared_ptr<BumpAllocator> alloc;
    function_ref<syntax::SyntaxNode*(SyntaxId)> syntax;
    function_ref<std::optional<parsing::Token>(TokenId)> token;
    function_ref<std::optional<SourceBuffer>(SourceId)> source;
    function_ref<const SourceLibrary*(LibraryId)> library;
    DiagnosticRestoreContext diagnostics;
};

struct SyntaxTreeCaptureContext {
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> syntax;
    function_ref<nonstd::expected<TokenId, std::string>(parsing::Token)> token;
    function_ref<nonstd::expected<SourceId, std::string>(BufferID)> source;
    function_ref<nonstd::expected<LibraryId, std::string>(const SourceLibrary&)> library;
    function_ref<nonstd::expected<LocationId, std::string>(SourceLocation)> location;
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> value;
};

// Discovers metadata-only edges in the enclosing artifact's identity tables.
// No per-tree source, syntax, token or value IDs are allocated here.
SLANG_EXPORT nonstd::expected<SyntaxTreeState, std::string> captureSyntaxTreeState(
    const syntax::SyntaxTree& tree, const SyntaxTreeCaptureContext& context,
    const SyntaxGraphLimits& limits = {});

// All references must already use the common graph's wire IDs. String interning
// shares the enclosing record table; no per-tree identity allocation occurs here.
SLANG_EXPORT nonstd::expected<std::array<OwnedRecord, 5>, std::string> encodeSyntaxTreeState(
    ObjectId owner, SyntaxTreeStateView value,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    const SyntaxGraphLimits& limits = {});

// IDs stay in the shared wire domains, without per-tree renumbering. Body strings
// are owned by the result; syntax/token/source/value referents are resolved later.
SLANG_EXPORT nonstd::expected<SyntaxTreeState, std::string> decodeSyntaxTreeState(
    const RecordTableView& view, const SyntaxTreeRecordGroup& group,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    const SyntaxGraphLimits& limits = {});

// Shared graph nodes and sources must already be restored. Each resulting tree
// retains the same arena, so another tree's destruction cannot invalidate them.
SLANG_EXPORT nonstd::expected<std::shared_ptr<syntax::SyntaxTree>, std::string>
restoreSyntaxTreeState(SyntaxTreeStateView value, const SyntaxTreeRestoreContext& context,
                       const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
