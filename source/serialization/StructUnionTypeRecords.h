// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SlcuRecordKind.h"
#include "SymbolRecords.h"

namespace slang::ast {
enum class SymbolKind;
}

namespace slang::serialization::detail {

SLANG_EXPORT std::optional<ast::SymbolKind> getStructUnionSymbolKind(RecordKind kind);
SLANG_EXPORT std::optional<RecordKind> getStructUnionRecordKind(ast::SymbolKind kind);

struct StructUnionTypePayload {
    SymbolPayload common;
    Reference canonical;
    uint32_t systemId = 0;
    // Signed bit0, four-state bit1, tagged bit2, soft bit3.
    uint32_t flags = 0;
    uint32_t bitWidth = 0;
    uint32_t tagBits = 0;
    uint64_t selectableWidth = 0;
    uint64_t bitstreamWidth = 0;
    std::vector<Reference> fields;
};

SLANG_EXPORT bool validatePackedStructPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateUnpackedStructPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validatePackedUnionPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateUnpackedUnionPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateStructUnionTypeState(const StructUnionTypePayload& value,
                                               std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeStructUnionTypePayload(
    const StructUnionTypePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<StructUnionTypePayload, std::string> decodeStructUnionTypePayload(
    std::span<const byte> bytes, ast::SymbolKind kind,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
