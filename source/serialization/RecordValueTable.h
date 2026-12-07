// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "RecordStringTable.h"
#include "ValueGraph.h"

namespace slang::serialization::detail {

// Continues the shared Value domain, including integer records emitted for tokens.
// Keep one instance and one RecordStringTable while appending records. Partial
// appends on failure contain complete records; callers must not publish that unit.
class SLANG_EXPORT RecordValueTable {
public:
    static nonstd::expected<RecordValueTable, std::string> create(
        std::span<const OwnedRecord> records, const ValueGraphLimits& limits = {});
    nonstd::expected<ValueId, std::string> intern(const ConstantValue& value,
                                                  RecordStringTable& strings,
                                                  std::vector<OwnedRecord>& records);

private:
    ValueGraphLimits limits;
    flat_hash_map<std::string, ValueId> values;
    flat_hash_set<uint64_t> ids;
    uint64_t nextId = 1;
    uint64_t bytes = 0;

    nonstd::expected<ValueId, std::string> append(OwnedRecord record,
                                                  std::vector<OwnedRecord>& records);
};

} // namespace slang::serialization::detail
