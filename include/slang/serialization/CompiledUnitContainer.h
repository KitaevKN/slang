// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <array>
#include <expected.hpp>
#include <span>
#include <string>
#include <vector>

#include "slang/util/Util.h"

namespace slang::serialization {

using Digest = std::array<uint8_t, 32>;

struct ContainerLimits {
    uint64_t maxBytes = uint64_t(1) << 30;
    uint32_t maxSections = 1024;
    uint64_t maxRecords = 10000000;
};

struct SectionDescriptor {
    uint32_t kind;
    uint32_t flags;
    uint64_t offset;
    uint64_t size;
    uint64_t recordCount;
};

/// Borrowed encoded section data; retained only for the duration of assembly.
struct SectionInput {
    uint32_t kind;
    uint32_t flags;
    uint64_t recordCount;
    std::span<const byte> bytes;
};

struct ContainerEnvelope {
    Digest compilerFingerprint;
    Digest fileDigest;
    std::vector<SectionDescriptor> sections;
};

/// Hashes exact bytes (source blobs and compatibility manifests).
SLANG_EXPORT Digest computeDigest(std::span<const byte> bytes);

/// Validates the v1 envelope, directory, padding and checksum only.
/// A successful result is NOT a validated compilation unit: record schemas,
/// object indexes, references and semantic invariants require further validation.
/// The result owns its descriptors and does not retain views into bytes.
SLANG_EXPORT nonstd::expected<ContainerEnvelope, std::string> readContainerEnvelope(
    std::span<const byte> bytes, const ContainerLimits& limits = {});

/// Assembles a canonical v1 envelope around already encoded section tables.
/// Sorts sections by kind, inserts zero alignment padding and computes SHA-256.
/// Like readContainerEnvelope, this does not validate record payload semantics.
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> writeContainerEnvelope(
    std::span<const SectionInput> sections, const Digest& compilerFingerprint,
    const ContainerLimits& limits = {});

} // namespace slang::serialization
