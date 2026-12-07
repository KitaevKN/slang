// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"
#include "SyntaxSnapshot.h"

namespace slang::serialization::detail {
namespace {

bool validCount(SyntaxFieldKind kind, uint64_t count) {
    switch (kind) {
        case SyntaxFieldKind::Token:
        case SyntaxFieldKind::Node:
            return count == 1;
        case SyntaxFieldKind::OptionalNode:
            return count <= 1;
        default:
            return true;
    }
}

RecordDomain elementDomain(SyntaxFieldKind kind, uint64_t index) {
    switch (kind) {
        case SyntaxFieldKind::Token:
        case SyntaxFieldKind::TokenList:
            return RecordDomain::Token;
        case SyntaxFieldKind::SeparatedList:
            return (index % 2) ? RecordDomain::Token : RecordDomain::Syntax;
        default:
            return RecordDomain::Syntax;
    }
}

bool readSyntax(std::span<const byte> payload, SyntaxPayload* result, uint64_t budget) {
    BinaryReader reader(payload);
    uint64_t kind, flags, parent, fieldCount, elementCount;
    if (!reader.read(kind, 4) || !reader.read(flags, 4) || flags > 1 || !reader.read(parent, 8) ||
        !readCount(reader, fieldCount, 8, budget) || !reader.read(elementCount, 8) ||
        elementCount > budget)
        return false;
    auto runtimeKind = WireEnum<syntax::SyntaxKind>::decode(uint32_t(kind));
    auto descriptors = runtimeKind ? getSyntaxFields(*runtimeKind) : std::nullopt;
    if (!descriptors || descriptors->size() != fieldCount)
        return false;
    // Keep two bounded cursors over the counts and elements; validation needs no
    // temporary array, even for nested variable-length fields.
    std::span<const byte> counts;
    if (fieldCount > reader.remaining() / 8 || !reader.readBytes(fieldCount * 8, counts) ||
        elementCount != reader.remaining() / 16 || reader.remaining() % 16)
        return false;
    BinaryReader countReader(counts);
    SyntaxPayload value;
    if (result) {
        value.kind = uint32_t(kind);
        value.containsEnum = flags != 0;
        value.parent = {parent};
        value.fields.resize(size_t(fieldCount));
    }
    for (size_t i = 0; i < descriptors->size(); i++) {
        uint64_t count;
        if (!countReader.read(count, 8) || count > elementCount ||
            !validCount((*descriptors)[i].kind, count))
            return false;
        elementCount -= count;
        if (result)
            value.fields[i].reserve(size_t(count));
        for (uint64_t j = 0; j < count; j++) {
            uint64_t domain, id;
            if (!reader.read(domain, 4) || !reader.readZeros(4) || !reader.read(id, 8) || !id ||
                domain != uint64_t(elementDomain((*descriptors)[i].kind, j)))
                return false;
            if (result)
                value.fields[i].push_back({RecordDomain(domain), id});
        }
    }
    if (elementCount || reader.remaining())
        return false;
    if (result)
        *result = std::move(value);
    return true;
}
} // namespace

bool validateSyntaxPayload(std::span<const byte> payload) {
    return readSyntax(payload, nullptr, UINT64_MAX);
}

bool validateSyntaxFields(const SyntaxPayload& value) {
    auto kind = WireEnum<syntax::SyntaxKind>::decode(value.kind);
    auto descriptors = kind ? getSyntaxFields(*kind) : std::nullopt;
    if (!descriptors || descriptors->size() != value.fields.size())
        return false;
    for (size_t i = 0; i < descriptors->size(); i++) {
        auto& field = value.fields[i];
        if (!validCount((*descriptors)[i].kind, field.size()))
            return false;
        for (size_t j = 0; j < field.size(); j++) {
            if (!field[j].id || field[j].domain != elementDomain((*descriptors)[i].kind, j))
                return false;
        }
    }
    return true;
}

std::vector<byte> encodeSyntax(const SyntaxPayload& value) {
    std::vector<byte> bytes;
    appendInteger(bytes, value.kind, 4);
    appendInteger(bytes, value.containsEnum, 4);
    writeId(bytes, value.parent);
    appendInteger(bytes, value.fields.size(), 8);
    uint64_t count = 0;
    for (auto& field : value.fields)
        count += field.size();
    appendInteger(bytes, count, 8);
    for (auto& field : value.fields)
        appendInteger(bytes, field.size(), 8);
    for (auto& field : value.fields) {
        for (auto element : field) {
            appendInteger(bytes, uint32_t(element.domain), 4);
            bytes.insert(bytes.end(), 4, byte{0});
            appendInteger(bytes, element.id, 8);
        }
    }
    return bytes;
}

nonstd::expected<SyntaxPayload, std::string> decodeSyntax(std::span<const byte> payload,
                                                          uint64_t maxItems) {
    SyntaxPayload result;
    if (!readSyntax(payload, &result, maxItems))
        return nonstd::make_unexpected("invalid syntax record"s);
    return result;
}
} // namespace slang::serialization::detail
