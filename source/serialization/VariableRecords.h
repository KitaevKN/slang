// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::ast {
enum class SymbolKind;
}

namespace slang::serialization::detail {

struct VariablePayload {
    SymbolPayload common;
    // Identity of this symbol's embedded DeclaredType, not a separately allocated type.
    ObjectId declaredType;
    uint32_t lifetime = 0;
    uint32_t flags = 0;
    std::vector<Reference> portBackrefs;
};

// Shared prefix for concrete variable-derived records. The expected kind is supplied
// by the concrete codec; the ordinary Variable entry points remain kind-specific.
SLANG_EXPORT bool validateVariableFields(std::span<const byte> bytes, ast::SymbolKind kind);
SLANG_EXPORT bool validateVariableFields(const VariablePayload& value, ast::SymbolKind kind,
                                         std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeVariableFields(
    const VariablePayload& value, ast::SymbolKind kind,
    std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<VariablePayload, std::string> decodeVariableFields(
    std::span<const byte> bytes, ast::SymbolKind kind,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000);

SLANG_EXPORT bool validateVariablePayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateVariableState(const VariablePayload& value,
                                        std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeVariablePayload(
    const VariablePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<VariablePayload, std::string> decodeVariablePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
