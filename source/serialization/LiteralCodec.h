// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionCodec.h"
#include "LiteralRecords.h"
#include "LiteralSnapshot.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<LiteralPayload, std::string> captureLiteral(
    const ast::Compilation& compilation, const ast::Expression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxTextBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<LiteralSnapshot, std::string> decodeLiteralSnapshot(
    const LiteralPayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxTextBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
