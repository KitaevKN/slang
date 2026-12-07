// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionCodec.h"
#include "NamedValueSnapshot.h"

namespace slang::serialization::detail {

struct NamedValuePayload {
    ExpressionPayload common;
    Reference symbol;
};

SLANG_EXPORT bool validateNamedValuePayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeNamedValuePayload(
    const NamedValuePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<NamedValuePayload, std::string> decodeNamedValuePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<NamedValuePayload, std::string> captureNamedValue(
    const ast::Compilation& compilation, const ast::NamedValueExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<NamedValueSnapshot, std::string> decodeNamedValueSnapshot(
    const NamedValuePayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
