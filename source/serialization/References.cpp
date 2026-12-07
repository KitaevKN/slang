// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "References.h"

#include "BinaryIO.h"

namespace slang::serialization::detail {
namespace {
bool validDomain(RecordDomain domain) {
    switch (domain) {
        case RecordDomain::Object:
        case RecordDomain::Syntax:
        case RecordDomain::Token:
        case RecordDomain::Trivia:
        case RecordDomain::String:
        case RecordDomain::SourceBlob:
        case RecordDomain::Source:
        case RecordDomain::Location:
        case RecordDomain::Value:
        case RecordDomain::Import:
        case RecordDomain::ExternalReference:
        case RecordDomain::Library:
            return true;
        default:
            return false;
    }
}
} // namespace

bool validateReference(const Reference& value, RecordDomain expectedDomain, bool nullable,
                       std::span<const BuiltinReference> builtins) {
    if (!validDomain(expectedDomain))
        return false;
    if (value.tag == ReferenceTag::Null)
        return nullable && value.domain == RecordDomain::None && !value.value;
    if (value.domain != expectedDomain || !value.value)
        return false;
    switch (value.tag) {
        case ReferenceTag::Local:
        case ReferenceTag::External:
            return true;
        case ReferenceTag::Builtin:
            for (auto& builtin : builtins) {
                if (builtin.domain == value.domain && builtin.code == value.value)
                    return true;
            }
            return false;
        default:
            return false;
    }
}

nonstd::expected<std::array<byte, 16>, std::string> encodeReference(
    const Reference& value, RecordDomain expectedDomain, bool nullable,
    std::span<const BuiltinReference> builtins) {
    if (!validateReference(value, expectedDomain, nullable, builtins))
        return nonstd::make_unexpected("invalid typed reference"s);
    std::array<byte, 16> bytes{};
    bytes[0] = byte(value.tag);
    bytes[1] = byte(value.domain);
    for (size_t i = 0; i < 8; i++)
        bytes[8 + i] = byte((value.value >> (8 * i)) & 0xff);
    return bytes;
}

nonstd::expected<Reference, std::string> decodeReference(
    std::span<const byte> bytes, RecordDomain expectedDomain, bool nullable,
    std::span<const BuiltinReference> builtins) {
    BinaryReader reader(bytes);
    uint64_t tag, domain, id;
    if (!reader.read(tag, 1) || !reader.read(domain, 1) || !reader.readZeros(6) ||
        !reader.read(id, 8) || reader.remaining())
        return nonstd::make_unexpected("invalid typed reference framing"s);
    Reference result{ReferenceTag(tag), RecordDomain(domain), id};
    if (!validateReference(result, expectedDomain, nullable, builtins))
        return nonstd::make_unexpected("invalid typed reference tag domain or identity"s);
    return result;
}

} // namespace slang::serialization::detail
