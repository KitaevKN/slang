// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ScopeRecords.h"

#include "DefinitionRecords.h"
#include "RecordIO.h"
#include "SlcuRecordKind.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {
namespace {
bool validFlags(uint32_t flags) {
    return flags < 64 && (!(flags & 32) || (flags & 16));
}

bool readPayload(std::span<const byte> bytes, ScopePayload* output, uint64_t budget) {
    BinaryReader reader(bytes);
    ScopePayload value;
    uint64_t flags, count;
    if (!readReferenceShape(reader, value.owner, RecordDomain::Object, false) ||
        value.owner.tag == ReferenceTag::External || !reader.read(flags, 4) ||
        !validFlags(uint32_t(flags)) || !reader.readZeros(4) ||
        !readCount(reader, count, 24, budget))
        return false;
    value.flags = uint32_t(flags);
    uint64_t previous = 0;
    for (uint64_t i = 0; i < count; i++) {
        ScopePayload::Member member;
        uint64_t index;
        if (!readReferenceShape(reader, member.symbol, RecordDomain::Object, false) ||
            member.symbol.tag != ReferenceTag::Local || !reader.read(index, 4) ||
            index < previous || !reader.readZeros(4))
            return false;
        previous = index;
        member.index = uint32_t(index);
        if (output)
            value.members.push_back(member);
    }
    auto readNames = [&](std::vector<ScopePayload::Name>& names, bool enabled) {
        uint64_t count;
        if (!readCount(reader, count, 24, budget) || (!enabled && count))
            return false;
        for (uint64_t i = 0; i < count; i++) {
            ScopePayload::Name name;
            if (!readId(reader, name.name) ||
                !readReferenceShape(reader, name.symbol, RecordDomain::Object, false))
                return false;
            if (output)
                names.push_back(name);
        }
        return true;
    };
    if (!readNames(value.names, true) || !readCount(reader, count, 16, budget) ||
        (!(flags & 16) && count))
        return false;
    for (uint64_t i = 0; i < count; i++) {
        Reference ref;
        if (!readReferenceShape(reader, ref, RecordDomain::Object, false) ||
            ref.tag != ReferenceTag::Local)
            return false;
        if (output)
            value.imports.push_back(ref);
    }
    if (!readNames(value.importedNames, (flags & 16) != 0) || reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateScopePayload(std::span<const byte> payload) {
    return readPayload(payload, nullptr, UINT64_MAX);
}

bool validateScopeState(const ScopePayload& value, std::span<const BuiltinReference> builtins) {
    auto validRef = [&](const Reference& ref) {
        return validateReference(ref, RecordDomain::Object, false, builtins);
    };
    if (!validFlags(value.flags) || !validRef(value.owner) ||
        value.owner.tag == ReferenceTag::External ||
        (!(value.flags & 16) && (!value.imports.empty() || !value.importedNames.empty())))
        return false;
    uint32_t previous = 0;
    for (auto& member : value.members) {
        if (!validRef(member.symbol) || member.symbol.tag != ReferenceTag::Local ||
            member.index < previous)
            return false;
        previous = member.index;
    }
    for (auto& ref : value.imports)
        if (!validRef(ref) || ref.tag != ReferenceTag::Local)
            return false;
    for (auto names : {&value.names, &value.importedNames})
        for (auto& name : *names)
            if (!name.name.value || !validRef(name.symbol))
                return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeScopePayload(
    const ScopePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateScopeState(value, builtins))
        return nonstd::make_unexpected("invalid scope state"s);
    std::vector<byte> bytes;
    auto writeRef = [&](const Reference& ref) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    };
    writeRef(value.owner);
    appendInteger(bytes, value.flags, 4);
    appendInteger(bytes, 0, 4);
    appendInteger(bytes, value.members.size(), 8);
    for (auto& member : value.members) {
        writeRef(member.symbol);
        appendInteger(bytes, member.index, 4);
        appendInteger(bytes, 0, 4);
    }
    auto writeNames = [&](const std::vector<ScopePayload::Name>& names) {
        appendInteger(bytes, names.size(), 8);
        for (auto& name : names) {
            writeId(bytes, name.name);
            writeRef(name.symbol);
        }
    };
    writeNames(value.names);
    appendInteger(bytes, value.imports.size(), 8);
    for (auto& ref : value.imports)
        writeRef(ref);
    writeNames(value.importedNames);
    return bytes;
}

nonstd::expected<ScopePayload, std::string> decodeScopePayload(
    std::span<const byte> payload, std::span<const BuiltinReference> builtins,
    uint64_t maxEntries) {
    ScopePayload value;
    if (!readPayload(payload, nullptr, maxEntries) || !readPayload(payload, &value, maxEntries) ||
        !validateScopeState(value, builtins))
        return nonstd::make_unexpected("invalid scope payload or entry limit"s);
    return value;
}

bool validateSymbolScopePayload(std::span<const byte> payload) {
    BinaryReader reader(payload);
    SymbolScopePayload value;
    uint64_t index;
    return readId(reader, value.owner) &&
           readReferenceShape(reader, value.parent, RecordDomain::Object, true) &&
           value.parent != localReference(value.owner) && reader.read(index, 4) &&
           reader.readZeros(4) && !reader.remaining();
}

nonstd::expected<std::vector<byte>, std::string> encodeSymbolScopePayload(
    const SymbolScopePayload& value, std::span<const BuiltinReference> builtins) {
    if (!value.owner.value || value.parent == localReference(value.owner) ||
        !validateReference(value.parent, RecordDomain::Object, true, builtins))
        return nonstd::make_unexpected("invalid symbol scope state"s);
    std::vector<byte> bytes;
    writeId(bytes, value.owner);
    auto parent = encodeReference(value.parent, RecordDomain::Object, true, builtins);
    bytes.insert(bytes.end(), parent->begin(), parent->end());
    appendInteger(bytes, value.index, 4);
    appendInteger(bytes, 0, 4);
    return bytes;
}

nonstd::expected<SymbolScopePayload, std::string> decodeSymbolScopePayload(
    std::span<const byte> payload, std::span<const BuiltinReference> builtins) {
    if (!validateSymbolScopePayload(payload))
        return nonstd::make_unexpected("invalid symbol scope payload"s);
    BinaryReader reader(payload);
    SymbolScopePayload value;
    uint64_t index;
    readId(reader, value.owner);
    readReferenceShape(reader, value.parent, RecordDomain::Object, true);
    reader.read(index, 4);
    value.index = uint32_t(index);
    if (!validateReference(value.parent, RecordDomain::Object, true, builtins))
        return nonstd::make_unexpected("invalid symbol scope parent reference"s);
    return value;
}

nonstd::expected<std::vector<SymbolScopeRecordGroup>, std::string> indexSymbolScopes(
    const RecordTableView& view, std::span<const BuiltinReference> builtins, uint64_t maxSymbols,
    uint64_t maxEntries, uint64_t maxDepth) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    auto records = view.getRecords();
    std::vector<SymbolScopeRecordGroup> result;
    flat_hash_map<uint64_t, size_t> symbols;
    for (size_t i = 0; i < records.size(); i++) {
        if (!isSymbolRecordKind(RecordKind(records[i].kind)))
            continue;
        if (result.size() >= maxSymbols)
            return fail("symbol scope owner limit exceeded");
        symbols.emplace(records[i].id, result.size());
        result.push_back({ObjectId{records[i].id}, i, SIZE_MAX, {}});
    }
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].kind != uint32_t(RecordKind::SymbolScope))
            continue;
        auto state = decodeSymbolScopePayload(view.getPayload(i), builtins);
        if (!state)
            return nonstd::make_unexpected(state.error());
        auto owner = symbols.find(state->owner.value);
        if (owner == symbols.end())
            return fail("symbol scope owner is not a local symbol record");
        auto& group = result[owner->second];
        if (group.attachmentRecord != SIZE_MAX)
            return fail("duplicate symbol scope attachment");
        group.attachmentRecord = i;
        group.state = *state;
        if (state->parent.tag == ReferenceTag::Local) {
            auto parent = symbols.find(state->parent.value);
            if (parent == symbols.end() ||
                !isScopeRecordKind(RecordKind(records[result[parent->second].symbolRecord].kind)))
                return fail("symbol scope parent is not a local scope record");
        }
    }
    for (auto& group : result) {
        if (group.attachmentRecord == SIZE_MAX)
            return fail("missing symbol scope attachment");
        if (records[group.symbolRecord].kind == uint32_t(RecordKind::Definition)) {
            auto definition = decodeDefinitionPayload(view.getPayload(group.symbolRecord), builtins,
                                                      maxEntries);
            if (!definition)
                return nonstd::make_unexpected(definition.error());
            if (definition->parent != group.state.parent || definition->index != group.state.index)
                return fail("definition and symbol scope attachment disagree");
        }
    }

    flat_hash_set<uint64_t> localScopes, builtinScopes, members;
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].kind != uint32_t(RecordKind::ScopeState))
            continue;
        if (!maxEntries)
            return fail("scope state entry limit exceeded");
        maxEntries--;
        auto scope = decodeScopePayload(view.getPayload(i), builtins, maxEntries);
        if (!scope)
            return nonstd::make_unexpected(scope.error());
        maxEntries -= scope->members.size() + scope->names.size() + scope->imports.size() +
                      scope->importedNames.size();
        auto& scopes = scope->owner.tag == ReferenceTag::Local ? localScopes : builtinScopes;
        if (!scopes.insert(scope->owner.value).second)
            return fail("duplicate scope state owner");
        if (scope->owner.tag == ReferenceTag::Local) {
            auto owner = symbols.find(scope->owner.value);
            if (owner == symbols.end() ||
                !isScopeRecordKind(RecordKind(records[result[owner->second].symbolRecord].kind)))
                return fail("scope state owner is not a local scope record");
        }
        for (auto& member : scope->members) {
            if (member.symbol.tag != ReferenceTag::Local)
                continue;
            auto owner = symbols.find(member.symbol.value);
            if (owner == symbols.end() || !members.insert(member.symbol.value).second)
                return fail("missing or multiply owned local scope member");
            auto& attachment = result[owner->second].state;
            if (attachment.parent != scope->owner || attachment.index != member.index)
                return fail("scope member disagrees with symbol attachment");
        }
    }
    for (auto& group : result)
        if (isScopeRecordKind(RecordKind(records[group.symbolRecord].kind)) &&
            !localScopes.contains(group.owner.value))
            return fail("missing local scope state");

    struct Visit {
        uint8_t state = 0;
        uint64_t depth = 0;
    };
    std::vector<Visit> visited(result.size());
    std::vector<size_t> path;
    for (size_t start = 0; start < result.size(); start++) {
        size_t current = start;
        while (current != SIZE_MAX && visited[current].state == 0) {
            if (path.size() >= maxDepth)
                return fail("symbol attachment depth limit exceeded");
            visited[current].state = 1;
            path.push_back(current);
            auto parent = result[current].state.parent;
            current = parent.tag == ReferenceTag::Local ? symbols.find(parent.value)->second
                                                        : SIZE_MAX;
        }
        if (current != SIZE_MAX && visited[current].state == 1)
            return fail("cycle in local symbol attachments");
        uint64_t depth = current == SIZE_MAX ? 0 : visited[current].depth;
        for (auto it = path.rbegin(); it != path.rend(); ++it) {
            if (depth >= maxDepth)
                return fail("symbol attachment depth limit exceeded");
            visited[*it] = {2, ++depth};
        }
        path.clear();
    }
    return result;
}

} // namespace slang::serialization::detail
