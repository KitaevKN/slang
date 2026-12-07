// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT

#include "slang/serialization/CompiledUnitContainer.h"

#include "BinaryIO.h"
#include <algorithm>
#include <picosha2.h>

namespace slang::serialization {

namespace {

constexpr std::array<uint8_t, 8> magic = {0x53, 0x4c, 0x43, 0x55, 0x41, 0x53, 0x54, 0};

void hashBytes(picosha2::hash256_one_by_one& hash, std::span<const byte> bytes) {
    if (!bytes.empty()) {
        const auto* begin = reinterpret_cast<const unsigned char*>(bytes.data());
        hash.process(begin, begin + bytes.size());
    }
}

Digest finishHash(picosha2::hash256_one_by_one& hash) {
    hash.finish();
    Digest result;
    hash.get_hash_bytes(result.begin(), result.end());
    return result;
}

bool allZero(std::span<const byte> bytes) {
    return std::ranges::all_of(bytes, [](byte b) { return b == byte{0}; });
}

} // namespace

Digest computeDigest(std::span<const byte> bytes) {
    picosha2::hash256_one_by_one hash;
    hashBytes(hash, bytes);
    return finishHash(hash);
}

nonstd::expected<ContainerEnvelope, std::string> readContainerEnvelope(
    std::span<const byte> bytes, const ContainerLimits& limits) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    if (bytes.size() > limits.maxBytes)
        return fail("compiled unit exceeds byte limit");
    if (bytes.size() < 128)
        return fail("truncated compiled unit header");
    for (size_t i = 0; i < magic.size(); i++) {
        if (std::to_integer<uint8_t>(bytes[i]) != magic[i])
            return fail("invalid compiled unit magic");
    }

    detail::BinaryReader header(bytes.subspan(8, 32));
    uint64_t major, minor, flags, headerSize, sectionCount, directoryOffset, fileSize;
    if (!header.read(major, 2) || !header.read(minor, 2) || !header.read(flags, 4) ||
        !header.read(headerSize, 4) || !header.read(sectionCount, 4) ||
        !header.read(directoryOffset, 8) || !header.read(fileSize, 8))
        return fail("truncated compiled unit header fields");
    if (major != 1 || minor != 0 || flags != 3 || headerSize != 128)
        return fail("unsupported compiled unit version or flags");
    if (fileSize != bytes.size() || !allZero(bytes.subspan(104, 24)))
        return fail("invalid compiled unit size or reserved header bytes");
    if (sectionCount > limits.maxSections || sectionCount < 17)
        return fail("invalid compiled unit section count");
    if (directoryOffset < 128 || directoryOffset % 8 || directoryOffset > fileSize ||
        sectionCount > (fileSize - directoryOffset) / 40)
        return fail("invalid compiled unit directory bounds");
    const auto directoryEnd = directoryOffset + sectionCount * 40;

    ContainerEnvelope result;
    for (size_t i = 0; i < 32; i++) {
        result.compilerFingerprint[i] = std::to_integer<uint8_t>(bytes[40 + i]);
        result.fileDigest[i] = std::to_integer<uint8_t>(bytes[72 + i]);
    }
    result.sections.reserve(size_t(sectionCount));
    detail::BinaryReader directory(
        bytes.subspan(size_t(directoryOffset), size_t(sectionCount * 40)));
    std::array<bool, 17> present{};
    uint64_t totalRecords = 0;
    for (uint64_t i = 0; i < sectionCount; i++) {
        uint64_t kind, sectionFlags, offset, size, count, reserved;
        if (!directory.read(kind, 4) || !directory.read(sectionFlags, 4) ||
            !directory.read(offset, 8) || !directory.read(size, 8) || !directory.read(count, 8) ||
            !directory.read(reserved, 8))
            return fail("truncated compiled unit directory entry");
        if (reserved || sectionFlags > 1 || !kind)
            return fail("invalid compiled unit section flags or reserved fields");
        if (kind <= 17) {
            if (present[size_t(kind - 1)] || sectionFlags != 1)
                return fail("duplicate or non-required mandatory compiled unit section");
            present[size_t(kind - 1)] = true;
        }
        else if (sectionFlags == 1) {
            return fail("unknown required compiled unit section");
        }
        if (count > limits.maxRecords - totalRecords)
            return fail("compiled unit exceeds record limit");
        totalRecords += count;
        if (offset % 8 || offset < 128 || offset > fileSize || size > fileSize - offset ||
            (offset < directoryEnd && offset + size > directoryOffset))
            return fail("invalid compiled unit section bounds");
        if (kind <= 17) {
            if (size < 8)
                return fail("truncated compiled unit section count");
            detail::BinaryReader table(bytes.subspan(size_t(offset), size_t(size)));
            uint64_t tableCount;
            if (!table.read(tableCount, 8) || tableCount != count)
                return fail("compiled unit section count mismatch");
            // Every table has at least a 24-byte record header per entry;
            // OBJECT_INDEX instead has exactly 40 bytes per entry.
            const uint64_t entrySize = kind == 14 ? 40 : 24;
            if (count > (size - 8) / entrySize || (kind == 14 && count * 40 != size - 8))
                return fail("invalid compiled unit table size");
        }
        result.sections.push_back({uint32_t(kind), uint32_t(sectionFlags), offset, size, count});
    }
    if (!std::ranges::all_of(present, [](bool value) { return value; }))
        return fail("missing mandatory compiled unit section");

    // Validate all occupied ranges, including the directory, before hashing.
    std::vector<std::pair<uint64_t, uint64_t>> ranges;
    ranges.reserve(result.sections.size() + 1);
    ranges.emplace_back(directoryOffset, directoryEnd);
    for (const auto& section : result.sections)
        ranges.emplace_back(section.offset, section.offset + section.size);
    std::ranges::sort(ranges);
    uint64_t end = 128;
    for (auto [begin, nextEnd] : ranges) {
        if (begin < end)
            return fail("overlapping compiled unit sections");
        if (!allZero(bytes.subspan(size_t(end), size_t(begin - end))))
            return fail("nonzero compiled unit padding");
        end = nextEnd;
    }
    if (!allZero(bytes.subspan(size_t(end))))
        return fail("nonzero compiled unit trailing padding");

    picosha2::hash256_one_by_one hash;
    hashBytes(hash, bytes.first(72));
    const std::array<byte, 32> zeros{};
    hashBytes(hash, zeros);
    hashBytes(hash, bytes.subspan(104));
    if (finishHash(hash) != result.fileDigest)
        return fail("compiled unit digest mismatch");
    return result;
}

nonstd::expected<std::vector<byte>, std::string> writeContainerEnvelope(
    std::span<const SectionInput> sections, const Digest& compilerFingerprint,
    const ContainerLimits& limits) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    if (sections.size() < 17 || sections.size() > limits.maxSections)
        return fail("invalid compiled unit section count");

    std::vector<const SectionInput*> ordered;
    ordered.reserve(sections.size());
    uint64_t size = 128 + uint64_t(sections.size()) * 40;
    uint64_t records = 0;
    const auto maxBytes = std::min<uint64_t>(limits.maxBytes, std::vector<byte>().max_size());
    for (const auto& section : sections) {
        if (section.recordCount > limits.maxRecords - records)
            return fail("compiled unit exceeds record limit");
        records += section.recordCount;
        if (size > maxBytes || section.bytes.size() > maxBytes - size)
            return fail("compiled unit exceeds byte limit");
        size += section.bytes.size();
        const auto padding = (8 - size % 8) % 8;
        if (padding > maxBytes - size)
            return fail("compiled unit exceeds byte limit");
        size += padding;
        ordered.push_back(&section);
    }
    std::ranges::sort(ordered, {}, [](const SectionInput* section) { return section->kind; });
    for (size_t i = 1; i < ordered.size(); i++) {
        if (ordered[i - 1]->kind == ordered[i]->kind)
            return fail("duplicate compiled unit section");
    }

    std::vector<byte> bytes;
    bytes.reserve(size_t(size));
    for (uint8_t b : magic)
        bytes.push_back(byte(b));
    detail::appendInteger(bytes, 1, 2);
    detail::appendInteger(bytes, 0, 2);
    detail::appendInteger(bytes, 3, 4);
    detail::appendInteger(bytes, 128, 4);
    detail::appendInteger(bytes, sections.size(), 4);
    detail::appendInteger(bytes, 128, 8);
    detail::appendInteger(bytes, size, 8);
    for (uint8_t b : compilerFingerprint)
        bytes.push_back(byte(b));
    bytes.resize(128, byte{0});

    uint64_t offset = 128 + uint64_t(sections.size()) * 40;
    for (const auto* section : ordered) {
        detail::appendInteger(bytes, section->kind, 4);
        detail::appendInteger(bytes, section->flags, 4);
        detail::appendInteger(bytes, offset, 8);
        detail::appendInteger(bytes, section->bytes.size(), 8);
        detail::appendInteger(bytes, section->recordCount, 8);
        detail::appendInteger(bytes, 0, 8);
        offset += section->bytes.size();
        offset += (8 - offset % 8) % 8;
    }
    for (const auto* section : ordered) {
        bytes.insert(bytes.end(), section->bytes.begin(), section->bytes.end());
        bytes.resize(bytes.size() + (8 - bytes.size() % 8) % 8, byte{0});
    }
    auto digest = computeDigest(bytes);
    for (size_t i = 0; i < digest.size(); i++)
        bytes[72 + i] = byte(digest[i]);

    // Keep writer and reader invariants in one place. A future record layer
    // must validate the record graph before calling this envelope assembler.
    auto validated = readContainerEnvelope(bytes, limits);
    if (!validated)
        return nonstd::make_unexpected(validated.error());
    return bytes;
}

} // namespace slang::serialization
