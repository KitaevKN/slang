// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "PatternRecords.h"
#include "PatternSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<PatternPayload, std::string> capturePattern(
    const ast::Pattern& pattern, const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)>
        expressionReference,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Pattern&)> patternReference,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxFields = 1'000'000);
SLANG_EXPORT nonstd::expected<PatternSnapshot, std::string> decodePatternSnapshot(
    const PatternPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ast::Pattern*(const Reference&)> resolvePattern,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxFields = 1'000'000);

} // namespace slang::serialization::detail
