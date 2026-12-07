// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionRecords.h"
#include "ExpressionSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<ExpressionPayload, std::string> captureExpressionPayload(
    const ExpressionSnapshot& value, const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<ExpressionSnapshot, std::string> restoreExpressionPayload(
    const ExpressionPayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
