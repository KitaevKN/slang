// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "EnumRecords.h"
#include "RecordReader.h"

namespace slang::serialization::detail {

struct EnumDeclarationRecordGroup {
    ObjectId id;
    size_t recordIndex;
    EnumDeclarationPayload payload;
};

// Validate declaration / value / embedded type / shared type identities before
// allocation. This does not resolve any native types or publish the enum index.
SLANG_EXPORT nonstd::expected<std::vector<EnumDeclarationRecordGroup>, std::string>
indexEnumDeclarations(const RecordTableView& view, std::span<const BuiltinReference> builtins = {},
                      uint64_t maxDeclarations = 1'000'000, uint64_t maxEntries = 8'000'000);

} // namespace slang::serialization::detail
