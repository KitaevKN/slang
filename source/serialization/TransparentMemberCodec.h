// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolCodec.h"

#include "slang/ast/symbols/MemberSymbols.h"

namespace slang::serialization::detail {

struct TransparentMemberPayload {
    SymbolPayload common;
    Reference wrapped;
};

SLANG_EXPORT bool validateTransparentMemberPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeTransparentMemberPayload(
    const TransparentMemberPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<TransparentMemberPayload, std::string> decodeTransparentMemberPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);
SLANG_EXPORT nonstd::expected<TransparentMemberPayload, std::string> captureTransparentMember(
    const ast::Compilation& compilation, const ast::TransparentMemberSymbol& symbol,
    const SymbolCaptureContext& context, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

// The wrapped symbol must already be allocated. No lookup or scope insertion is
// performed; parent/index are restored by the common graph publication phases.
SLANG_EXPORT nonstd::expected<void, std::string> restoreTransparentMember(
    ast::Compilation& compilation, ast::TransparentMemberSymbol& symbol,
    const TransparentMemberPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
