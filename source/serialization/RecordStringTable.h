// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SourceGraphCodec.h"

namespace slang::serialization::detail {

// Continues the shared string table when later components add their records.
class SLANG_EXPORT RecordStringTable {
public:
    static nonstd::expected<RecordStringTable, std::string> create(
        std::span<const OwnedRecord> records, uint64_t maxStrings, uint64_t maxBytes);
    nonstd::expected<StringId, std::string> intern(std::string_view text,
                                                   std::vector<OwnedRecord>& records);

private:
    flat_hash_map<std::string, StringId> strings;
    uint64_t nextId = 1;
    uint64_t remainingStrings = 0;
    uint64_t remainingBytes = 0;
};

} // namespace slang::serialization::detail
