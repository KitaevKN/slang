// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "BinaryIO.h"
#include "References.h"

namespace slang::serialization::detail {

// Framing only: builtin identities are checked against the trusted catalogue by
// the owning decoder before references can be resolved or published.
inline bool readReferenceShape(BinaryReader& reader, Reference& ref, RecordDomain domain,
                               bool nullable) {
    uint64_t tag, encodedDomain;
    if (!reader.read(tag, 1) || !reader.read(encodedDomain, 1) || !reader.readZeros(6) ||
        !reader.read(ref.value, 8))
        return false;
    ref.tag = ReferenceTag(tag);
    ref.domain = RecordDomain(encodedDomain);
    const BuiltinReference shape{ref.domain, ref.value};
    return validateReference(ref, domain, nullable, std::span(&shape, 1));
}

template<RecordDomain Domain>
bool readId(BinaryReader& reader, LocalId<Domain>& id, bool nullable = false) {
    return reader.read(id.value, 8) && (nullable || id.value);
}

template<RecordDomain Domain>
void writeId(std::vector<byte>& bytes, LocalId<Domain> id) {
    appendInteger(bytes, id.value, 8);
}

inline bool readBool(BinaryReader& reader, bool& result) {
    uint64_t value;
    if (!reader.read(value, 1) || value > 1)
        return false;
    result = value != 0;
    return true;
}

inline bool readCount(BinaryReader& reader, uint64_t& count, uint64_t stride, uint64_t& budget) {
    if (!reader.read(count, 8) || count > reader.remaining() / stride || count > budget)
        return false;
    budget -= count;
    return true;
}

} // namespace slang::serialization::detail
