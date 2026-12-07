// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "RecordStringTable.h"

namespace slang::serialization::detail {

nonstd::expected<RecordStringTable, std::string> RecordStringTable::create(
    std::span<const OwnedRecord> records, uint64_t maxStrings, uint64_t maxBytes) {
    RecordStringTable result;
    result.remainingStrings = maxStrings;
    result.remainingBytes = maxBytes;
    for (auto& record : records) {
        if (record.kind != RecordKind::StringBytes)
            continue;
        if (!record.id || record.id == UINT64_MAX || !result.remainingStrings ||
            record.payload.size() < 8 || record.payload.size() - 8 > result.remainingBytes)
            return nonstd::make_unexpected("string table identity or resource limit"s);
        auto text = decodeString(record.payload);
        if (!text)
            return nonstd::make_unexpected(text.error());
        result.remainingStrings--;
        result.remainingBytes -= text->size();
        result.strings.emplace(std::move(*text), StringId{record.id});
        result.nextId = std::max(result.nextId, record.id + 1);
    }
    return result;
}

nonstd::expected<StringId, std::string> RecordStringTable::intern(
    std::string_view text, std::vector<OwnedRecord>& records) {
    auto key = std::string(text);
    if (auto it = strings.find(key); it != strings.end())
        return it->second;
    if (!remainingStrings || text.size() > remainingBytes || nextId == UINT64_MAX)
        return nonstd::make_unexpected("string table resource limit exceeded"s);
    remainingStrings--;
    remainingBytes -= text.size();
    StringId id{nextId++};
    records.push_back({RecordKind::StringBytes, id.value, encodeString(text)});
    strings.emplace(std::move(key), id);
    return id;
}

} // namespace slang::serialization::detail
