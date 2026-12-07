// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DefinitionRegistryRecords.h"

#include "RecordIO.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, DefinitionRegistryPayload* output, uint64_t budget) {
    BinaryReader reader(bytes);
    auto ids = [&](std::vector<ObjectId>* target) {
        uint64_t count;
        if (!readCount(reader, count, 8, budget))
            return false;
        if (target)
            target->reserve(size_t(count));
        for (uint64_t i = 0; i < count; i++) {
            ObjectId id;
            if (!readId(reader, id))
                return false;
            if (target)
                target->push_back(id);
        }
        return true;
    };
    if (!ids(output ? &output->ownedDefinitions : nullptr))
        return false;
    uint64_t count;
    if (!readCount(reader, count, 40, budget))
        return false;
    if (output)
        output->names.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        DefinitionRegistryPayload::Name entry;
        if (!readId(reader, entry.name) ||
            !readReferenceShape(reader, entry.scope, RecordDomain::Object, true) ||
            !readBool(reader, entry.hasNestedDefinition) || !reader.readZeros(7) ||
            !ids(output ? &entry.definitions : nullptr))
            return false;
        if (output)
            output->names.push_back(std::move(entry));
    }
    if (!readCount(reader, count, 32, budget))
        return false;
    if (output)
        output->syntax.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        DefinitionRegistryPayload::Syntax entry;
        if (!readId(reader, entry.syntax) ||
            !readReferenceShape(reader, entry.scope, RecordDomain::Object, true) ||
            !readId(reader, entry.definition))
            return false;
        if (output)
            output->syntax.push_back(entry);
    }
    return !reader.remaining();
}
auto key(uint64_t id, const Reference& scope) {
    return std::tuple{id, uint8_t(scope.tag), uint8_t(scope.domain), scope.value};
}
} // namespace

bool validateDefinitionRegistryPayload(std::span<const byte> bytes) {
    return readPayload(bytes, nullptr, UINT64_MAX);
}

bool validateDefinitionRegistryState(const DefinitionRegistryPayload& value,
                                     std::span<const BuiltinReference> builtins) {
    flat_hash_set<uint64_t> owned;
    for (auto id : value.ownedDefinitions)
        if (!id.value || !owned.insert(id.value).second)
            return false;
    flat_hash_set<decltype(key(0, {}))> names, syntax;
    for (auto& entry : value.names) {
        if (!entry.name.value || !names.insert(key(entry.name.value, entry.scope)).second ||
            !validateReference(entry.scope, RecordDomain::Object, true, builtins))
            return false;
        if (entry.scope.tag == ReferenceTag::Null) {
            if (entry.definitions.empty() && !entry.hasNestedDefinition)
                return false;
        }
        else if (entry.definitions.size() != 1 || !entry.hasNestedDefinition)
            return false;
        flat_hash_set<uint64_t> seen;
        for (auto id : entry.definitions)
            if (!id.value || !seen.insert(id.value).second)
                return false;
    }
    for (auto& entry : value.syntax) {
        if (!entry.syntax.value || !owned.contains(entry.definition.value) ||
            !validateReference(entry.scope, RecordDomain::Object, true, builtins) ||
            !syntax.insert(key(entry.syntax.value, entry.scope)).second)
            return false;
    }
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeDefinitionRegistryPayload(
    const DefinitionRegistryPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateDefinitionRegistryState(value, builtins))
        return nonstd::make_unexpected("invalid definition registry state"s);
    std::vector<byte> bytes;
    auto ids = [&](const std::vector<ObjectId>& values) {
        appendInteger(bytes, values.size(), 8);
        for (auto id : values)
            writeId(bytes, id);
    };
    auto scope = [&](const Reference& ref) {
        auto encoded = encodeReference(ref, RecordDomain::Object, true, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    };
    ids(value.ownedDefinitions);
    appendInteger(bytes, value.names.size(), 8);
    for (auto& entry : value.names) {
        writeId(bytes, entry.name);
        scope(entry.scope);
        appendInteger(bytes, entry.hasNestedDefinition, 8);
        ids(entry.definitions);
    }
    appendInteger(bytes, value.syntax.size(), 8);
    for (auto& entry : value.syntax) {
        writeId(bytes, entry.syntax);
        scope(entry.scope);
        writeId(bytes, entry.definition);
    }
    return bytes;
}

nonstd::expected<DefinitionRegistryPayload, std::string> decodeDefinitionRegistryPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries,
    uint64_t maxBytes) {
    if (bytes.size() > maxBytes || !readPayload(bytes, nullptr, maxEntries))
        return nonstd::make_unexpected("invalid definition registry framing or limits"s);
    DefinitionRegistryPayload result;
    if (!readPayload(bytes, &result, maxEntries) ||
        !validateDefinitionRegistryState(result, builtins))
        return nonstd::make_unexpected("invalid definition registry references"s);
    return result;
}

} // namespace slang::serialization::detail
