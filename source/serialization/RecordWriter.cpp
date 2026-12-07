// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "RecordWriter.h"

#include "BinaryIO.h"
#include <algorithm>
#include <array>
#include <limits>
#include <tuple>

namespace slang::serialization::detail {

nonstd::expected<std::vector<byte>, std::string> writeRecordTables(
    std::span<const RecordInput> records, const Digest& compilerFingerprint,
    const ContainerLimits& limits) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    // Header, 17 directory entries and 17 empty tables.
    uint64_t size = 944;
    if (limits.maxSections < 17 || limits.maxBytes < size || records.size() > limits.maxRecords)
        return fail("compiled unit record output limit exceeded");
    if (records.size() > (limits.maxBytes - size) / 24)
        return fail("compiled unit record output limit exceeded");
    auto addSize = [&](uint64_t amount) {
        if (amount > limits.maxBytes - size)
            return false;
        size += amount;
        return true;
    };
    struct Entry {
        const RecordInput* input;
        const RecordSchema* schema;
    };
    std::vector<Entry> entries;
    entries.reserve(records.size());
    auto schemas = getRecordSchemas();
    uint64_t count = records.size();
    for (auto& input : records) {
        auto it = std::ranges::find(schemas, uint32_t(input.kind), &RecordSchema::kind);
        if (it == schemas.end())
            return fail("unknown compiled unit record kind");
        if ((it->domain == RecordDomain::None) != (input.id == 0))
            return fail("invalid compiled unit record identity");
        if (!addSize(24) || !addSize(input.payload.size()) ||
            !addSize((8 - input.payload.size() % 8) % 8))
            return fail("compiled unit record output limit exceeded");
        if (input.id) {
            if (count == limits.maxRecords || !addSize(40))
                return fail("compiled unit index output limit exceeded");
            count++;
        }
        entries.push_back({&input, &*it});
    }
    if (size > std::numeric_limits<size_t>::max())
        return fail("compiled unit output size is not representable");
    std::stable_sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        return std::tie(a.schema->section, a.schema->domain, a.input->id, a.schema->kind) <
               std::tie(b.schema->section, b.schema->domain, b.input->id, b.schema->kind);
    });
    std::array<std::vector<byte>, 17> tables;
    std::array<uint64_t, 17> counts{};
    for (auto& table : tables)
        appendInteger(table, 0, 8);
    std::vector<RecordDescriptor> index;
    index.reserve(size_t(count - records.size()));
    for (auto& entry : entries) {
        auto& input = *entry.input;
        auto& schema = *entry.schema;
        auto& table = tables[schema.section - 1];
        if (input.id)
            index.push_back({schema.domain, input.id, schema.kind, schema.section, table.size(),
                             input.payload.size() + 24});
        appendInteger(table, input.id, 8);
        appendInteger(table, schema.kind, 4);
        appendInteger(table, 1, 2);
        appendInteger(table, 0, 2);
        appendInteger(table, input.payload.size(), 8);
        table.insert(table.end(), input.payload.begin(), input.payload.end());
        table.insert(table.end(), (8 - table.size() % 8) % 8, byte{0});
        counts[schema.section - 1]++;
    }
    std::ranges::sort(index, [](const auto& a, const auto& b) {
        return std::tie(a.domain, a.id) < std::tie(b.domain, b.id);
    });
    auto& indexTable = tables[13];
    counts[13] = index.size();
    for (auto& record : index) {
        appendInteger(indexTable, uint32_t(record.domain), 4);
        appendInteger(indexTable, record.section, 4);
        appendInteger(indexTable, record.id, 8);
        appendInteger(indexTable, record.offsetInSection, 8);
        appendInteger(indexTable, record.size, 8);
        appendInteger(indexTable, record.kind, 4);
        appendInteger(indexTable, 0, 4);
    }
    std::array<SectionInput, 17> sections;
    for (size_t i = 0; i < tables.size(); i++) {
        for (size_t b = 0; b < 8; b++)
            tables[i][b] = byte((counts[i] >> (8 * b)) & 255);
        sections[i] = {uint32_t(i + 1), 1, counts[i], tables[i]};
    }
    auto result = writeContainerEnvelope(sections, compilerFingerprint, limits);
    if (!result)
        return result;
    // Reuse the reader's schema cardinality, duplicate identity and index checks.
    // Success here still does not establish RegisteredUnit or graph validity.
    auto validated = readRecordTables(*result, schemas, limits, limits.maxBytes);
    if (!validated)
        return nonstd::make_unexpected(validated.error());
    return result;
}

} // namespace slang::serialization::detail
