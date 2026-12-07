// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct EnumValuePayload {
    SymbolPayload common;
    ObjectId declaredType;
    Reference declaration;
    ValueId value;
    std::vector<Reference> portBackrefs;
};

struct EnumDeclarationPayload {
    SyntaxId syntax;
    Reference scope;
    // The separately allocated DeclaredType shared by the value symbols, not
    // any value's embedded DeclaredType. Absent exactly when values is empty.
    ObjectId sharedType;
    std::vector<ObjectId> values;
};

SLANG_EXPORT bool validateEnumValuePayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateEnumValueState(const EnumValuePayload& value,
                                         std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeEnumValuePayload(
    const EnumValuePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<EnumValuePayload, std::string> decodeEnumValuePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

SLANG_EXPORT bool validateEnumDeclarationPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateEnumDeclarationState(const EnumDeclarationPayload& value,
                                               std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeEnumDeclarationPayload(
    const EnumDeclarationPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<EnumDeclarationPayload, std::string> decodeEnumDeclarationPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
