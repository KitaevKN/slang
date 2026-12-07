// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionRecords.h"
#include "SlcuRecordKind.h"

#include "slang/numeric/Time.h"

namespace slang::ast {
enum class ExpressionKind;
}

namespace slang::serialization::detail {

struct LiteralPayload {
    ExpressionPayload common;
    ValueId integer;
    uint32_t flags = 0;
    uint64_t realBits = 0;
    std::optional<TimeScale> timeScale;
    uint32_t bit = 0;
    StringId text;
    StringId rawText;
};

SLANG_EXPORT std::optional<RecordKind> getLiteralRecordKind(ast::ExpressionKind kind);
SLANG_EXPORT std::optional<ast::ExpressionKind> getLiteralExpressionKind(RecordKind kind);

SLANG_EXPORT bool validateIntegerLiteralPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateRealLiteralPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateTimeLiteralPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateUnbasedLiteralPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateNullLiteralPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateUnboundedLiteralPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateStringLiteralPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateLiteralState(const LiteralPayload& value,
                                       std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeLiteralPayload(
    const LiteralPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<LiteralPayload, std::string> decodeLiteralPayload(
    std::span<const byte> bytes, ast::ExpressionKind kind,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
