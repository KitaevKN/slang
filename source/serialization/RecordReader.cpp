// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "RecordReader.h"

#include "BinaryIO.h"
#include "PrimitiveRecords.h"
#include <algorithm>
#include <tuple>

namespace slang::serialization::detail {

namespace {
nonstd::expected<std::vector<RecordDescriptor>, std::string> readTables(
    std::span<const byte> bytes, const ContainerEnvelope& envelope,
    std::span<const RecordSchema> schema, uint64_t maxDescriptorBytes) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };

    // Validate the trusted registry too: ambiguous entries are programming errors
    // which must not accidentally broaden the accepted file language.
    std::vector<const RecordSchema*> kinds;
    kinds.reserve(schema.size());
    for (const auto& entry : schema) {
        if (!entry.kind || !entry.section || entry.section > 17 || entry.section == 14 ||
            uint32_t(entry.domain) > 12 || entry.minCount > entry.maxCount ||
            !entry.validatePayload)
            return fail("invalid compiled unit record schema");
        kinds.push_back(&entry);
    }
    std::ranges::sort(kinds, {}, [](const RecordSchema* s) { return s->kind; });
    for (size_t i = 1; i < kinds.size(); i++) {
        if (kinds[i - 1]->kind == kinds[i]->kind)
            return fail("duplicate compiled unit record schema kind");
    }
    std::vector<uint64_t> counts(kinds.size());
    uint64_t total = 0;
    const SectionDescriptor* indexSection = nullptr;
    for (const auto& section : envelope.sections) {
        if (section.kind == 14)
            indexSection = &section;
        else if (section.kind <= 17)
            total += section.recordCount; // Already bounded in envelope validation.
    }
    if (total > maxDescriptorBytes / sizeof(RecordDescriptor))
        return fail("compiled unit exceeds descriptor allocation limit");
    std::vector<RecordDescriptor> records;
    records.reserve(size_t(total));
    for (const auto& section : envelope.sections) {
        if (section.kind > 17 || section.kind == 14)
            continue;
        BinaryReader reader(bytes.subspan(size_t(section.offset), size_t(section.size)));
        uint64_t count;
        if (!reader.read(count, 8))
            return fail("truncated compiled unit record count");
        for (uint64_t i = 0; i < count; i++) {
            const auto offset = reader.position();
            uint64_t id, kind, version, flags, size;
            if (!reader.read(id, 8) || !reader.read(kind, 4) || !reader.read(version, 2) ||
                !reader.read(flags, 2) || !reader.read(size, 8))
                return fail("truncated compiled unit record header");
            if (version != 1 || flags)
                return fail("unsupported compiled unit record version or flags");
            auto it = std::ranges::lower_bound(kinds, kind, {},
                                               [](const RecordSchema* s) { return s->kind; });
            if (it == kinds.end() || (*it)->kind != kind)
                return fail("unknown compiled unit record kind");
            const auto& entry = **it;
            if (entry.section != section.kind ||
                ((entry.domain == RecordDomain::None) != (id == 0)))
                return fail("invalid compiled unit record section or identity");
            auto& occurrences = counts[size_t(it - kinds.begin())];
            if (occurrences == entry.maxCount)
                return fail("compiled unit record cardinality exceeded");
            occurrences++;
            std::span<const byte> payload;
            if (!reader.readBytes(size, payload))
                return fail("truncated compiled unit record payload");
            if (!entry.validatePayload(payload))
                return fail("invalid compiled unit record payload");
            if (!reader.readZeros((8 - reader.position() % 8) % 8))
                return fail("invalid compiled unit record padding");
            records.push_back({entry.domain, id, uint32_t(kind), section.kind, offset, size + 24});
        }
        if (reader.remaining())
            return fail("trailing bytes in compiled unit record table");
    }
    for (size_t i = 0; i < kinds.size(); i++) {
        if (counts[i] < kinds[i]->minCount)
            return fail("missing mandatory compiled unit record");
    }

    // Sort descriptors, not payloads. Declaration / member order remains in the
    // payload schema. Service records have no index entry and retain file order.
    std::stable_sort(records.begin(), records.end(), [](const auto& a, const auto& b) {
        return std::tie(a.domain, a.id) < std::tie(b.domain, b.id);
    });
    auto first = std::ranges::find_if(records, [](const auto& record) { return record.id != 0; });
    SLANG_ASSERT(indexSection);
    if (indexSection->recordCount != uint64_t(records.end() - first))
        return fail("compiled unit index cardinality mismatch");
    BinaryReader index(
        bytes.subspan(size_t(indexSection->offset + 8), size_t(indexSection->size - 8)));
    for (auto it = first; it != records.end(); ++it) {
        if (it != first && it->domain == (it - 1)->domain && it->id == (it - 1)->id)
            return fail("duplicate compiled unit record identity");
        uint64_t domain, section, id, offset, size, kind, reserved;
        if (!index.read(domain, 4) || !index.read(section, 4) || !index.read(id, 8) ||
            !index.read(offset, 8) || !index.read(size, 8) || !index.read(kind, 4) ||
            !index.read(reserved, 4))
            return fail("truncated compiled unit index entry");
        if (reserved || domain != uint32_t(it->domain) || section != it->section || id != it->id ||
            offset != it->offsetInSection || size != it->size || kind != it->kind)
            return fail("compiled unit index does not match record table");
    }
    return records;
}

} // namespace

nonstd::expected<std::vector<RecordDescriptor>, std::string> readRecordTables(
    std::span<const byte> bytes, std::span<const RecordSchema> schema,
    const ContainerLimits& limits, uint64_t maxDescriptorBytes) {
    auto envelope = readContainerEnvelope(bytes, limits);
    if (!envelope)
        return nonstd::make_unexpected(envelope.error());
    return readTables(bytes, *envelope, schema, maxDescriptorBytes);
}

RecordTableView::RecordTableView(std::span<const byte> bytes, ContainerEnvelope envelope,
                                 std::vector<RecordDescriptor> records) :
    bytes(bytes), envelope(std::move(envelope)), records(std::move(records)) {
    for (auto& section : this->envelope.sections) {
        if (section.kind < sectionOffsets.size())
            sectionOffsets[section.kind] = section.offset;
    }
}

nonstd::expected<RecordTableView, std::string> RecordTableView::read(std::span<const byte> bytes,
                                                                     const ContainerLimits& limits,
                                                                     uint64_t maxDescriptorBytes) {
    auto envelope = readContainerEnvelope(bytes, limits);
    if (!envelope)
        return nonstd::make_unexpected(envelope.error());
    auto records = readTables(bytes, *envelope, getRecordSchemas(), maxDescriptorBytes);
    if (!records)
        return nonstd::make_unexpected(records.error());
    return RecordTableView(bytes, std::move(*envelope), std::move(*records));
}

std::span<const byte> RecordTableView::getPayload(size_t index) const {
    SLANG_ASSERT(index < records.size());
    auto& record = records[index];
    return bytes.subspan(size_t(sectionOffsets[record.section] + record.offsetInSection + 24),
                         size_t(record.size - 24));
}

std::optional<size_t> RecordTableView::find(RecordDomain domain, uint64_t id) const {
    if (domain == RecordDomain::None || !id)
        return {};
    auto it = std::ranges::lower_bound(records, std::pair{domain, id}, {},
                                       [](const RecordDescriptor& record) {
                                           return std::pair{record.domain, record.id};
                                       });
    if (it == records.end() || it->domain != domain || it->id != id)
        return {};
    return size_t(it - records.begin());
}

} // namespace slang::serialization::detail
