// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "RegistrationRecords.h"

#include "RecordIO.h"
#include "TimeScaleIO.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, RegistrationPayload* value,
                 std::span<const byte>& root, uint64_t& budget) {
    BinaryReader reader(bytes);
    uint64_t size, flags;
    if (!reader.read(size, 8) || !reader.readBytes(size, root) || !validateScopePayload(root) ||
        !reader.read(flags, 8) || flags > 1)
        return false;
    if (value)
        value->anyElemsWithTimescales = flags != 0;
    auto ids = [&]<typename T>(std::vector<T>* target) {
        uint64_t count;
        if (!readCount(reader, count, 8, budget))
            return false;
        if (target)
            target->reserve(size_t(count));
        for (uint64_t i = 0; i < count; i++) {
            T id;
            if (!readId(reader, id))
                return false;
            if (target)
                target->push_back(id);
        }
        return true;
    };
    if (!ids(value ? &value->units : static_cast<std::vector<ObjectId>*>(nullptr)) ||
        !ids(value ? &value->trees : static_cast<std::vector<ObjectId>*>(nullptr)) ||
        !ids(value ? &value->packages : static_cast<std::vector<ObjectId>*>(nullptr)) ||
        !ids(value ? &value->libraries : static_cast<std::vector<LibraryId>*>(nullptr)) ||
        !ids(value ? &value->globalInstantiations : static_cast<std::vector<StringId>*>(nullptr)))
        return false;
    uint64_t count;
    if (!readCount(reader, count, 64, budget))
        return false;
    if (value)
        value->metadata.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        RegistrationPayload::Metadata entry;
        uint64_t drive;
        if (!readId(reader, entry.syntax) ||
            !readReferenceShape(reader, entry.tree, RecordDomain::Object, true) ||
            (entry.tree.tag != ReferenceTag::Null && entry.tree.tag != ReferenceTag::Local) ||
            !readReferenceShape(reader, entry.defaultNetType, RecordDomain::Object, true) ||
            !reader.read(flags, 4) || flags > 3 || !reader.read(drive, 4))
            return false;
        auto decoded = WireEnum<ast::UnconnectedDrive>::decode(uint32_t(drive));
        if (!decoded)
            return false;
        entry.unconnectedDrive = *decoded;
        entry.cellDefine = (flags & 1) != 0;
        TimeScale scale;
        if (!readTimeValue(reader, scale.base, (flags & 2) != 0) ||
            !readTimeValue(reader, scale.precision, (flags & 2) != 0))
            return false;
        if (flags & 2)
            entry.timeScale = scale;
        if (value)
            value->metadata.push_back(entry);
    }
    return !reader.remaining();
}

} // namespace

bool validateRegistrationState(const RegistrationPayload& value,
                               std::span<const BuiltinReference> builtins) {
    if (!validateScopeState(value.root, builtins) ||
        value.root.owner.tag != ReferenceTag::Builtin ||
        value.root.members.size() != value.units.size())
        return false;
    auto uniqueIds = []<typename T>(const std::vector<T>& ids) {
        flat_hash_set<uint64_t> seen;
        for (auto id : ids) {
            if (!id.value || !seen.insert(id.value).second)
                return false;
        }
        return true;
    };
    if (!uniqueIds(value.units) || !uniqueIds(value.trees) || !uniqueIds(value.packages) ||
        !uniqueIds(value.libraries) || !uniqueIds(value.globalInstantiations))
        return false;
    for (size_t i = 0; i < value.units.size(); i++) {
        if (value.root.members[i].symbol != localReference(value.units[i]))
            return false;
    }
    flat_hash_set<uint64_t> syntax;
    flat_hash_set<uint64_t> trees;
    for (auto id : value.trees)
        trees.insert(id.value);
    for (auto& entry : value.metadata) {
        if (!entry.syntax.value || !syntax.insert(entry.syntax.value).second ||
            !validateReference(entry.tree, RecordDomain::Object, true, builtins) ||
            (entry.tree.tag != ReferenceTag::Null && entry.tree.tag != ReferenceTag::Local) ||
            (entry.tree.tag == ReferenceTag::Local && !trees.contains(entry.tree.value)) ||
            !validateReference(entry.defaultNetType, RecordDomain::Object, true, builtins) ||
            !validTimeScale(entry.timeScale) ||
            !WireEnum<ast::UnconnectedDrive>::encode(entry.unconnectedDrive))
            return false;
    }
    return true;
}

bool validateRegistrationPayload(std::span<const byte> bytes) {
    std::span<const byte> root;
    uint64_t budget = UINT64_MAX;
    return readPayload(bytes, nullptr, root, budget);
}

nonstd::expected<std::vector<byte>, std::string> encodeRegistrationPayload(
    const RegistrationPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateRegistrationState(value, builtins))
        return nonstd::make_unexpected("invalid compilation registration state"s);
    auto root = encodeScopePayload(value.root, builtins);
    if (!root)
        return nonstd::make_unexpected(root.error());
    std::vector<byte> bytes;
    appendInteger(bytes, root->size(), 8);
    bytes.insert(bytes.end(), root->begin(), root->end());
    appendInteger(bytes, value.anyElemsWithTimescales, 8);
    auto ids = [&](const auto& values) {
        appendInteger(bytes, values.size(), 8);
        for (auto id : values)
            writeId(bytes, id);
    };
    ids(value.units);
    ids(value.trees);
    ids(value.packages);
    ids(value.libraries);
    ids(value.globalInstantiations);
    appendInteger(bytes, value.metadata.size(), 8);
    for (auto& entry : value.metadata) {
        writeId(bytes, entry.syntax);
        for (auto ref : {entry.tree, entry.defaultNetType}) {
            auto encoded = encodeReference(ref, RecordDomain::Object, true, builtins);
            bytes.insert(bytes.end(), encoded->begin(), encoded->end());
        }
        appendInteger(bytes,
                      uint32_t(entry.cellDefine) | (uint32_t(entry.timeScale.has_value()) << 1), 4);
        appendInteger(bytes, *WireEnum<ast::UnconnectedDrive>::encode(entry.unconnectedDrive), 4);
        writeTimeScale(bytes, entry.timeScale);
    }
    return bytes;
}

nonstd::expected<RegistrationPayload, std::string> decodeRegistrationPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries,
    uint64_t maxBytes) {
    if (bytes.size() > maxBytes)
        return nonstd::make_unexpected("compilation registration byte limit exceeded"s);
    RegistrationPayload value;
    std::span<const byte> root;
    // Validate framing and all counts before allocating any metadata vectors.
    auto budget = maxEntries;
    if (!readPayload(bytes, nullptr, root, budget))
        return nonstd::make_unexpected("invalid compilation registration payload"s);
    auto scope = decodeScopePayload(root, builtins, budget);
    if (!scope)
        return nonstd::make_unexpected(scope.error());
    budget = maxEntries;
    if (!readPayload(bytes, &value, root, budget))
        return nonstd::make_unexpected("invalid compilation registration payload"s);
    value.root = std::move(*scope);
    if (!validateRegistrationState(value, builtins))
        return nonstd::make_unexpected("invalid compilation registration references"s);
    return value;
}

} // namespace slang::serialization::detail
