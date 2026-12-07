// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <optional>

#include "slang/serialization/CompiledUnitContainer.h"

namespace slang::serialization::detail {

// Wire codes are independent of native AST / syntax enumeration values.
enum class RecordDomain : uint32_t {
    None = 0,
    Object = 1,
    Syntax = 2,
    Token = 3,
    Trivia = 4,
    String = 5,
    SourceBlob = 6,
    Source = 7,
    Location = 8,
    Value = 9,
    Import = 10,
    ExternalReference = 11,
    Library = 12
};

struct RecordSchema {
    uint32_t kind;
    uint32_t section;
    RecordDomain domain;
    uint64_t minCount;
    uint64_t maxCount;
    bool (*validatePayload)(std::span<const byte>);
};

struct RecordDescriptor {
    RecordDomain domain;
    uint64_t id;
    uint32_t kind;
    uint32_t section;
    uint64_t offsetInSection;
    uint64_t size;
};

/// Validates table framing, registered kind payloads, and the complete index
/// bijection. Does not resolve edges or enforce RegisteredUnit semantics.
/// Schema entries are trusted application data, never read from the artifact.
/// Results contain offsets only; input storage need not survive the call.
SLANG_EXPORT nonstd::expected<std::vector<RecordDescriptor>, std::string> readRecordTables(
    std::span<const byte> bytes, std::span<const RecordSchema> schema,
    const ContainerLimits& limits = {}, uint64_t maxDescriptorBytes = uint64_t(256) << 20);

// Borrowed image with the production registry and index already validated.
// Component readers share it instead of validating and hashing the same image
// repeatedly. The caller must keep the bytes unchanged for the view's lifetime.
class SLANG_EXPORT RecordTableView {
public:
    static nonstd::expected<RecordTableView, std::string> read(
        std::span<const byte> bytes, const ContainerLimits& limits = {},
        uint64_t maxDescriptorBytes = uint64_t(256) << 20);

    std::span<const RecordDescriptor> getRecords() const { return records; }
    const ContainerEnvelope& getEnvelope() const { return envelope; }
    std::span<const byte> getPayload(size_t index) const;
    std::optional<size_t> find(RecordDomain domain, uint64_t id) const;

private:
    RecordTableView(std::span<const byte> bytes, ContainerEnvelope envelope,
                    std::vector<RecordDescriptor> records);
    std::span<const byte> bytes;
    ContainerEnvelope envelope;
    std::vector<RecordDescriptor> records;
    std::array<uint64_t, 18> sectionOffsets{};
};

} // namespace slang::serialization::detail
