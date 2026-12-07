// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DeferredMemberRecords.h"
#include "DeferredMemberSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<DeferredMemberPayload, std::string> captureDeferredMember(
    const ast::Compilation& compilation, const ast::Symbol& symbol,
    const SymbolCaptureContext& context, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<DeferredMemberSnapshot, std::string> decodeDeferredMemberSnapshot(
    const DeferredMemberPayload& value, const SymbolRestoreContext& context,
    uint64_t maxAttributes = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<ast::Symbol*, std::string> restoreDeferredMember(
    ast::Compilation& compilation, const DeferredMemberPayload& value,
    const SymbolRestoreContext& context, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
