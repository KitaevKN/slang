// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DeclaredTypeRecords.h"
#include "DeclaredTypeSnapshot.h"

#include "slang/util/Function.h"

namespace slang::serialization::detail {

using VariableDimensions = syntax::SyntaxList<syntax::VariableDimensionSyntax>;

struct DeclaredTypeCaptureContext {
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> symbol;
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType;
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> expression;
    function_ref<nonstd::expected<Reference, std::string>(const VariableDimensions&)> dimensions;
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> syntax;
    function_ref<nonstd::expected<LocationId, std::string>(SourceLocation)> location;
    std::span<const BuiltinReference> builtins;
};

struct DeclaredTypeRestoreContext {
    function_ref<const ast::Symbol*(const Reference&)> symbol;
    function_ref<const ast::DeclaredType*(const Reference&)> declaredType;
    function_ref<const ast::Expression*(const Reference&)> expression;
    function_ref<const VariableDimensions*(const Reference&)> dimensions;
    function_ref<const syntax::SyntaxNode*(SyntaxId)> syntax;
    function_ref<nonstd::expected<SourceLocation, std::string>(LocationId)> location;
    std::span<const BuiltinReference> builtins;
};

// Typed callbacks must check wire target kinds before returning native objects.
// Dimension identities can designate fields of syntax nodes or owned containers.
SLANG_EXPORT nonstd::expected<DeclaredTypePayload, std::string> captureDeclaredType(
    const ast::DeclaredType& type, const DeclaredTypeCaptureContext& context);
SLANG_EXPORT nonstd::expected<DeclaredTypeSnapshot, std::string> decodeDeclaredTypeSnapshot(
    const DeclaredTypePayload& value, const DeclaredTypeRestoreContext& context);

} // namespace slang::serialization::detail
