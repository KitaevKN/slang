// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"
#include "SlcuRecordKind.h"
#include "TokenRecords.h"

#include "slang/ast/Patterns.h"

namespace slang::serialization::detail {

struct CommonPatternPayload {
    uint32_t kind = 0;
    SyntaxId syntax;
    LocationId start;
    LocationId end;
    bool operator==(const CommonPatternPayload&) const = default;
};

struct PatternPayload {
    struct Field {
        Reference symbol;
        Reference pattern;
        bool operator==(const Field&) const = default;
    };
    CommonPatternPayload common;
    Reference expression;
    Reference symbol;
    Reference child;
    std::vector<Field> fields;
    bool operator==(const PatternPayload&) const = default;
};

SLANG_EXPORT std::optional<RecordKind> getPatternRecordKind(ast::PatternKind kind);
SLANG_EXPORT std::optional<ast::PatternKind> getPatternKind(RecordKind kind);
SLANG_EXPORT bool validateInvalidPatternPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateWildcardPatternPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateConstantPatternPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateVariablePatternPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateTaggedPatternPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateStructurePatternPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validatePatternState(const PatternPayload& value,
                                       std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodePatternPayload(
    const PatternPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<PatternPayload, std::string> decodePatternPayload(
    std::span<const byte> bytes, ast::PatternKind kind,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxFields = 1'000'000);

} // namespace slang::serialization::detail
