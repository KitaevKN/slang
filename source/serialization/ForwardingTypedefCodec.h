// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ForwardingTypedefRecords.h"
#include "ForwardingTypedefSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<ForwardingTypedefPayload, std::string> captureForwardingTypedef(
    const ast::Compilation& compilation, const ast::ForwardingTypedefSymbol& symbol,
    const SymbolCaptureContext& context, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<ForwardingTypedefSnapshot, std::string>
decodeForwardingTypedefSnapshot(const ForwardingTypedefPayload& value,
                                const SymbolRestoreContext& context,
                                uint64_t maxAttributes = 1'000'000,
                                uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
