// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"
#include "SymbolSnapshot.h"

#include "slang/util/Function.h"

namespace slang::serialization::detail {

struct SymbolCaptureContext {
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> string;
    function_ref<nonstd::expected<LocationId, std::string>(SourceLocation)> location;
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> syntax;
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> symbol;
};
struct SymbolRestoreContext {
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> string;
    function_ref<nonstd::expected<SourceLocation, std::string>(LocationId)> location;
    function_ref<const syntax::SyntaxNode*(SyntaxId)> syntax;
    function_ref<const ast::Symbol*(const Reference&)> symbol;
};

SLANG_EXPORT nonstd::expected<std::vector<Reference>, std::string> captureAttributeReferences(
    std::span<const ast::AttributeSymbol* const> attributes,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> symbol,
    uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<std::vector<const ast::AttributeSymbol*>, std::string>
restoreAttributeReferences(std::span<const Reference> attributes,
                           function_ref<const ast::Symbol*(const Reference&)> symbol,
                           uint64_t maxAttributes = 1'000'000);

SLANG_EXPORT nonstd::expected<SymbolPayload, std::string> captureSymbolPayload(
    const SymbolSnapshot& value, const SymbolCaptureContext& context,
    uint64_t maxAttributes = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<SymbolSnapshot, std::string> restoreSymbolPayload(
    const SymbolPayload& value, const SymbolRestoreContext& context,
    uint64_t maxAttributes = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeSymbolSnapshot(
    const SymbolSnapshot& value, const SymbolCaptureContext& context,
    uint64_t maxAttributes = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<SymbolSnapshot, std::string> decodeSymbolSnapshot(
    std::span<const byte> bytes, const SymbolRestoreContext& context,
    uint64_t maxAttributes = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
