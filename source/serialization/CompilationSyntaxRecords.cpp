// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationSyntaxRecords.h"

#include "RecordIO.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, CompilationSyntaxPayload* output, uint64_t budget) {
    BinaryReader reader(bytes);
    uint64_t count;
    if (!readCount(reader, count, 32, budget))
        return false;
    if (output)
        output->externDefinitions.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        CompilationSyntaxPayload::ExternDefinition entry;
        if (!readId(reader, entry.name) ||
            !readReferenceShape(reader, entry.scope, RecordDomain::Object, false) ||
            !readId(reader, entry.syntax))
            return false;
        if (output)
            output->externDefinitions.push_back(entry);
    }
    if (!readCount(reader, count, 56, budget))
        return false;
    if (output)
        output->outOfBlockDeclarations.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        CompilationSyntaxPayload::OutOfBlockDeclaration entry;
        uint64_t index;
        if (!readId(reader, entry.className) || !readId(reader, entry.declName) ||
            !readReferenceShape(reader, entry.scope, RecordDomain::Object, false) ||
            !readId(reader, entry.syntax) || !readId(reader, entry.name) ||
            !reader.read(index, 4) || !index || !readBool(reader, entry.used) ||
            !reader.readZeros(3))
            return false;
        entry.index = uint32_t(index);
        if (output)
            output->outOfBlockDeclarations.push_back(entry);
    }
    if (!readCount(reader, count, 16, budget))
        return false;
    if (output)
        output->referenceUsage.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        CompilationSyntaxPayload::ReferenceUsage entry;
        uint64_t flags;
        if (!readId(reader, entry.syntax) || !reader.read(flags, 1) || !flags || flags > 3 ||
            !reader.readZeros(7))
            return false;
        entry.read = (flags & 1) != 0;
        entry.written = (flags & 2) != 0;
        if (output)
            output->referenceUsage.push_back(entry);
    }
    return !reader.remaining();
}
auto scopeKey(const Reference& ref) {
    return std::tuple{uint8_t(ref.tag), uint8_t(ref.domain), ref.value};
}
} // namespace

bool validateCompilationSyntaxPayload(std::span<const byte> bytes) {
    return readPayload(bytes, nullptr, UINT64_MAX);
}

bool validateCompilationSyntaxState(const CompilationSyntaxPayload& value,
                                    std::span<const BuiltinReference> builtins) {
    flat_hash_set<std::tuple<uint64_t, decltype(scopeKey({}))>> externs;
    for (auto& entry : value.externDefinitions) {
        if (!entry.name.value || !entry.syntax.value ||
            !validateReference(entry.scope, RecordDomain::Object, false, builtins) ||
            !externs.emplace(entry.name.value, scopeKey(entry.scope)).second)
            return false;
    }
    flat_hash_set<std::tuple<uint64_t, uint64_t, decltype(scopeKey({}))>> outOfBlock;
    for (auto& entry : value.outOfBlockDeclarations) {
        if (!entry.className.value || !entry.declName.value || !entry.syntax.value ||
            !entry.name.value || !entry.index ||
            !validateReference(entry.scope, RecordDomain::Object, false, builtins) ||
            !outOfBlock.emplace(entry.className.value, entry.declName.value, scopeKey(entry.scope))
                 .second)
            return false;
    }
    flat_hash_set<uint64_t> references;
    for (auto& entry : value.referenceUsage) {
        if (!entry.syntax.value || (!entry.read && !entry.written) ||
            !references.emplace(entry.syntax.value).second)
            return false;
    }
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeCompilationSyntaxPayload(
    const CompilationSyntaxPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateCompilationSyntaxState(value, builtins))
        return nonstd::make_unexpected("invalid compilation syntax state"s);
    std::vector<byte> bytes;
    auto scope = [&](const Reference& ref) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    };
    appendInteger(bytes, value.externDefinitions.size(), 8);
    for (auto& entry : value.externDefinitions) {
        writeId(bytes, entry.name);
        scope(entry.scope);
        writeId(bytes, entry.syntax);
    }
    appendInteger(bytes, value.outOfBlockDeclarations.size(), 8);
    for (auto& entry : value.outOfBlockDeclarations) {
        writeId(bytes, entry.className);
        writeId(bytes, entry.declName);
        scope(entry.scope);
        writeId(bytes, entry.syntax);
        writeId(bytes, entry.name);
        appendInteger(bytes, entry.index, 4);
        appendInteger(bytes, entry.used, 4);
    }
    appendInteger(bytes, value.referenceUsage.size(), 8);
    for (auto& entry : value.referenceUsage) {
        writeId(bytes, entry.syntax);
        appendInteger(bytes, uint8_t(entry.read) | (uint8_t(entry.written) << 1), 8);
    }
    return bytes;
}

nonstd::expected<CompilationSyntaxPayload, std::string> decodeCompilationSyntaxPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries,
    uint64_t maxBytes) {
    if (bytes.size() > maxBytes || !readPayload(bytes, nullptr, maxEntries))
        return nonstd::make_unexpected("invalid compilation syntax framing or limits"s);
    CompilationSyntaxPayload result;
    if (!readPayload(bytes, &result, maxEntries) ||
        !validateCompilationSyntaxState(result, builtins))
        return nonstd::make_unexpected("invalid compilation syntax references"s);
    return result;
}

} // namespace slang::serialization::detail
