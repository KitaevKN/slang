// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SourceRecords.h"

namespace slang::serialization::detail {

// Explicit wire v1 tags, not native object classifications.
enum class ReferenceTag : uint8_t { Null = 0, Local = 1, Builtin = 2, External = 3 };

struct Reference {
    ReferenceTag tag = ReferenceTag::Null;
    RecordDomain domain = RecordDomain::None;
    uint64_t value = 0;
    bool operator==(const Reference&) const = default;
};

struct BuiltinReference {
    RecordDomain domain;
    uint64_t code;
};

// The caller supplies the registered builtin codes for the current restore schema.
// This does not resolve LOCAL / EXTERNAL identities or check native target kinds.
SLANG_EXPORT bool validateReference(const Reference& value, RecordDomain expectedDomain,
                                    bool nullable, std::span<const BuiltinReference> builtins);
SLANG_EXPORT nonstd::expected<std::array<byte, 16>, std::string> encodeReference(
    const Reference& value, RecordDomain expectedDomain, bool nullable,
    std::span<const BuiltinReference> builtins);
SLANG_EXPORT nonstd::expected<Reference, std::string> decodeReference(
    std::span<const byte> bytes, RecordDomain expectedDomain, bool nullable,
    std::span<const BuiltinReference> builtins);

// Construction helpers prevent accidental mixing of local ID domains.
template<RecordDomain Domain>
Reference localReference(LocalId<Domain> id) {
    return id.value ? Reference{ReferenceTag::Local, Domain, id.value} : Reference{};
}

using ExternalReferenceId = LocalId<RecordDomain::ExternalReference>;
template<RecordDomain Domain>
Reference externalReference(ExternalReferenceId id) {
    return id.value ? Reference{ReferenceTag::External, Domain, id.value} : Reference{};
}

} // namespace slang::serialization::detail
