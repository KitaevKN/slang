// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "RecordValueTable.h"

#include "slang/serialization/CompiledUnitFormat.h"

namespace slang::serialization::detail {
namespace {
std::string keyOf(const OwnedRecord& record) {
    std::string key(1, char(record.kind));
    key.append(reinterpret_cast<const char*>(record.payload.data()), record.payload.size());
    return key;
}
} // namespace

nonstd::expected<RecordValueTable, std::string> RecordValueTable::create(
    std::span<const OwnedRecord> records, const ValueGraphLimits& limits) {
    RecordValueTable table;
    table.limits = limits;
    for (auto& record : records) {
        if (record.kind != RecordKind::IntegerValue && record.kind != RecordKind::ConstantValue)
            continue;
        if (!record.id || table.ids.size() >= limits.maxValues ||
            !table.ids.insert(record.id).second)
            return nonstd::make_unexpected("value table identity or count limit"s);
        if (record.payload.size() >= (limits.maxBytes - table.bytes) / 2)
            return nonstd::make_unexpected("value table byte limit exceeded"s);
        if (record.kind == RecordKind::IntegerValue) {
            if (validateIntegerPayload(record.payload, limits.maxIntegerBits) !=
                IntegerDecodeError::None)
                return nonstd::make_unexpected("invalid seeded integer value"s);
        }
        else if (!decodeConstantPayload(record.payload, limits.maxEdges)) {
            return nonstd::make_unexpected("invalid seeded constant value"s);
        }
        table.bytes += 2 * (record.payload.size() + 1);
        table.values.emplace(keyOf(record), ValueId{record.id});
    }
    return table;
}

nonstd::expected<ValueId, std::string> RecordValueTable::append(OwnedRecord record,
                                                                std::vector<OwnedRecord>& records) {
    auto key = keyOf(record);
    if (auto it = values.find(key); it != values.end())
        return it->second;
    if (ids.size() >= limits.maxValues || record.payload.size() >= (limits.maxBytes - bytes) / 2)
        return nonstd::make_unexpected("value table resource limit exceeded"s);
    while (ids.contains(nextId)) {
        if (nextId == UINT64_MAX)
            return nonstd::make_unexpected("value identity space exhausted"s);
        nextId++;
    }
    ValueId id{nextId};
    record.id = id.value;
    bytes += 2 * (record.payload.size() + 1);
    ids.insert(id.value);
    values.emplace(std::move(key), id);
    records.push_back(std::move(record));
    return id;
}

nonstd::expected<ValueId, std::string> RecordValueTable::intern(const ConstantValue& root,
                                                                RecordStringTable& strings,
                                                                std::vector<OwnedRecord>& records) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    struct Work {
        const ConstantValue* value;
        std::vector<const ConstantValue*> children;
        size_t next = 0;
        bool entered = false;
    };
    std::vector<Work> work;
    flat_hash_map<const ConstantValue*, ValueId> completed;
    flat_hash_set<const ConstantValue*> active;
    uint64_t nodes = 0, edges = 0, captureBytes = 0;
    auto consume = [&](uint64_t size) {
        if (size > limits.maxBytes - captureBytes)
            return false;
        captureBytes += size;
        return true;
    };
    work.push_back({&root, {}});
    while (!work.empty()) {
        auto& current = work.back();
        auto& value = *current.value;
        if (work.size() > limits.maxDepth)
            return fail("constant capture depth limit exceeded");
        if (!current.entered) {
            if (nodes == limits.maxExpandedValues)
                return fail("constant capture node limit exceeded");
            if (!consume(sizeof(Work) + 4 * sizeof(std::pair<const ConstantValue*, ValueId>) +
                         4 * sizeof(const ConstantValue*)))
                return fail("constant capture storage limit exceeded");
            nodes++;
            active.insert(&value);
            current.entered = true;
            auto reserve = [&](size_t count) {
                if (count > limits.maxEdges - edges ||
                    count > (limits.maxBytes - captureBytes) / sizeof(const ConstantValue*))
                    return false;
                edges += count;
                captureBytes += count * sizeof(const ConstantValue*);
                current.children.reserve(count);
                return true;
            };
            if (value.isUnpacked()) {
                if (!reserve(value.elements().size()))
                    return fail("constant capture edge limit");
                for (auto& child : value.elements())
                    current.children.push_back(&child);
            }
            else if (value.isMap()) {
                if (!value.map())
                    return fail("absent constant map storage");
                if (value.map()->size() > (SIZE_MAX - 1) / 2 ||
                    !reserve(value.map()->size() * 2 + 1))
                    return fail("constant capture edge limit");
                current.children.push_back(&value.map()->defaultValue);
                for (auto& [key, child] : *value.map()) {
                    current.children.push_back(&key);
                    current.children.push_back(&child);
                }
            }
            else if (value.isQueue()) {
                if (!value.queue())
                    return fail("absent constant queue storage");
                if (!reserve(value.queue()->size()))
                    return fail("constant capture edge limit");
                for (auto& child : *value.queue())
                    current.children.push_back(&child);
            }
            else if (value.isUnion()) {
                if (!value.unionVal())
                    return fail("absent constant union storage");
                if (!reserve(1))
                    return fail("constant capture edge limit");
                current.children.push_back(&value.unionVal()->value);
            }
            else if (value.isInteger() &&
                     (value.integer().getBitWidth() > limits.maxIntegerBits ||
                      16 + ((uint64_t(value.integer().getBitWidth()) + 63) / 64) * 16 >
                          limits.maxBytes / 2)) {
                return fail("constant capture integer width limit");
            }
            else if (value.isString() && value.str().size() > limits.maxBytes) {
                return fail("constant capture string limit");
            }
        }
        if (current.next < current.children.size()) {
            auto child = current.children[current.next++];
            if (active.contains(child))
                return fail("cyclic native constant values");
            if (!completed.contains(child))
                work.push_back({child, {}});
            continue;
        }
        auto string = [&](std::string_view text) { return strings.intern(text, records); };
        auto child = [&](const ConstantValue& input) -> nonstd::expected<ValueId, std::string> {
            auto it = completed.find(&input);
            if (it == completed.end())
                return fail("unvisited constant child");
            return it->second;
        };
        // Identity is replaced only after content interning. It is not retained in the key.
        auto record = encodeConstantValue(value, ValueId{1}, string, child);
        if (!record)
            return fail(record.error());
        auto id = append(std::move(*record), records);
        if (!id)
            return fail(id.error());
        completed.emplace(&value, *id);
        active.erase(&value);
        work.pop_back();
    }
    return completed.at(&root);
}

} // namespace slang::serialization::detail
