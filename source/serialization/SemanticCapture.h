// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DimensionCodec.h"
#include "ObjectTable.h"
#include "SymbolCodec.h"
#include "SyntaxTreeCodec.h"

namespace slang::serialization::detail {

struct SemanticCaptureContext {
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> string;
    function_ref<nonstd::expected<LocationId, std::string>(SourceLocation)> location;
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> syntax;
    function_ref<nonstd::expected<Reference, std::string>(const SourceLibrary&)> library;
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> value;
    function_ref<nonstd::expected<SyntaxTreeState, std::string>(const syntax::SyntaxTree&)> tree;
    function_ref<nonstd::expected<std::optional<SyntaxFieldAnchor>, std::string>(
        const DimensionList&)>
        dimensionAnchor;
    std::span<const BuiltinReference> builtins;
};

// Capture one queued local identity and discover its outgoing semantic edges in
// the same table. Scope state is emitted with its owner, without a second ID.
// A failed capture can have discovered edges or interned data: discard the attempt.
// Unsupported concrete kinds are errors, never omitted records. The caller walks
// the growing queue and enforces whole-artifact limits and checkpoint validity.
SLANG_EXPORT nonstd::expected<std::vector<OwnedRecord>, std::string> captureSemanticObject(
    const ast::Compilation& compilation, ObjectTable& objects, ObjectId id,
    const SemanticCaptureContext& context, const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
