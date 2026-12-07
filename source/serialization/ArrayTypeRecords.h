// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SlcuRecordKind.h"
#include "SymbolRecords.h"

#include "slang/ast/Symbol.h"

namespace slang::serialization::detail {

SLANG_EXPORT std::optional<ast::SymbolKind> getArraySymbolKind(RecordKind kind);
SLANG_EXPORT std::optional<RecordKind> getArrayRecordKind(ast::SymbolKind kind);

struct ArrayTypePayload {
    SymbolPayload common;
    Reference canonical;
    Reference elementType;
    Reference indexType;
    int32_t left = 0;
    int32_t right = 0;
    uint32_t bitWidth = 0;
    uint32_t flags = 0;
    uint32_t maxBound = 0;
    uint64_t selectableWidth = 0;
    uint64_t bitstreamWidth = 0;
};

SLANG_EXPORT bool validateArrayTypePayload(std::span<const byte> bytes, ast::SymbolKind kind);
SLANG_EXPORT bool validatePackedArrayPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateFixedArrayPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateDynamicArrayPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateOpenArrayPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateAssociativeArrayPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateQueueTypePayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateArrayTypeState(const ArrayTypePayload& value,
                                         std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeArrayTypePayload(
    const ArrayTypePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ArrayTypePayload, std::string> decodeArrayTypePayload(
    std::span<const byte> bytes, ast::SymbolKind kind,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
