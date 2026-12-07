// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DiagnosticRecords.h"
#include "SyntaxGraphCodec.h"
#include "SyntaxOptions.h"
#include "TreeMetadataRecords.h"
#include "ValueGraph.h"

#include "slang/syntax/SyntaxTree.h"

namespace slang::serialization::detail {

struct SyntaxTreeGraph {
    SyntaxGraph graph;
    TreeMetadataPayload tree;
    PreprocessorMetadataPayload preprocessor;
    SyntaxOptions options;
    DiagnosticGraph diagnostics;
    std::vector<ConstantValue> diagnosticValues;
};

inline ValueGraphLimits getTreeValueLimits(const SyntaxGraphLimits& limits) {
    ValueGraphLimits result;
    result.maxValues = limits.maxObjects;
    result.maxEdges = limits.maxEdges;
    result.maxExpandedValues = limits.maxEdges;
    result.maxBytes = limits.maxBytes;
    result.maxDepth = std::min(result.maxDepth, limits.maxDepth);
    result.maxIntegerBits = SVInt::MAX_BITS;
    return result;
}

// Captures the completed syntax stage, including its raw diagnostics.
SLANG_EXPORT nonstd::expected<SyntaxTreeGraph, std::string> captureSyntaxTreeGraph(
    const syntax::SyntaxTree& tree, const SyntaxGraphLimits& limits = {});

SLANG_EXPORT nonstd::expected<void, std::string> validateSyntaxTreeGraph(
    const SyntaxTreeGraph& value, const SyntaxGraphLimits& limits = {});

SLANG_EXPORT nonstd::expected<std::vector<OwnedRecord>, std::string> encodeSyntaxTreeGraph(
    const SyntaxTreeGraph& value, const SyntaxGraphLimits& limits = {});

// Restores saved diagnostics with the source graph before publishing the tree.
SLANG_EXPORT nonstd::expected<std::shared_ptr<syntax::SyntaxTree>, std::string>
restoreSyntaxTreeGraph(SourceManager& manager, const SyntaxTreeGraph& value,
                       std::span<const SourceLibrary* const> libraries,
                       const SyntaxGraphLimits& limits = {});

// Reads the tree component of an image using one common validated record view.
// This does not establish semantic RegisteredUnit validity.
SLANG_EXPORT nonstd::expected<SyntaxTreeGraph, std::string> decodeSyntaxTreeGraph(
    const RecordTableView& view, const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
