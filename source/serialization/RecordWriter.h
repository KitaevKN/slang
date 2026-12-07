// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "PrimitiveRecords.h"

namespace slang::serialization::detail {

struct RecordInput {
    RecordKind kind;
    uint64_t id;
    std::span<const byte> payload;
};

// Assemble registered typed records, section tables and their complete index.
// This validates wire framing and payloads, not cross-record graph semantics.
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> writeRecordTables(
    std::span<const RecordInput> records, const Digest& compilerFingerprint,
    const ContainerLimits& limits = {});

} // namespace slang::serialization::detail
