// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "EnumGraph.h"

#include "DeclaredTypeRecords.h"
#include "SlcuRecordKind.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {

nonstd::expected<std::vector<EnumDeclarationRecordGroup>, std::string> indexEnumDeclarations(
    const RecordTableView& view, std::span<const BuiltinReference> builtins,
    uint64_t maxDeclarations, uint64_t maxEntries) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    auto records = view.getRecords();
    std::vector<EnumDeclarationRecordGroup> result;
    flat_hash_map<uint64_t, uint64_t> owners;
    flat_hash_set<uint64_t> sharedTypes;
    auto find = [&](ObjectId id, RecordKind kind) -> std::optional<size_t> {
        auto index = view.find(RecordDomain::Object, id.value);
        if (!index || records[*index].kind != uint32_t(kind))
            return std::nullopt;
        return index;
    };
    for (size_t i = 0; i < records.size(); i++) {
        auto& record = records[i];
        if (record.kind != uint32_t(RecordKind::EnumDeclaration))
            continue;
        if (result.size() >= maxDeclarations)
            return fail("enum declaration count limit exceeded");
        auto payload = decodeEnumDeclarationPayload(view.getPayload(i), builtins, maxEntries);
        if (!payload)
            return nonstd::make_unexpected(payload.error());
        maxEntries -= payload->values.size();
        if (payload->scope.tag == ReferenceTag::Local) {
            auto scope = view.find(RecordDomain::Object, payload->scope.value);
            if (!scope || !isScopeRecordKind(RecordKind(records[*scope].kind)))
                return fail("enum declaration scope is not a scope record");
        }
        if (payload->sharedType.value) {
            auto sharedIndex = find(payload->sharedType, RecordKind::DeclaredType);
            if (!sharedIndex || !sharedTypes.emplace(payload->sharedType.value).second)
                return fail("missing or multiply owned enum shared type");
            auto shared = decodeDeclaredTypePayload(view.getPayload(*sharedIndex), builtins);
            if (!shared)
                return nonstd::make_unexpected(shared.error());
            // EnumValues has wire bit18, as declared in the schema. This is a
            // separate object even though its parent is the first value symbol.
            if (shared->parent != localReference(payload->values.front()) || shared->hasLink ||
                shared->typeSyntax != payload->syntax || !(shared->flags & (uint32_t(1) << 18)))
                return fail("invalid enum shared type ownership or state");
        }
        for (auto id : payload->values) {
            auto valueIndex = find(id, RecordKind::EnumValue);
            if (!valueIndex || !owners.emplace(id.value, record.id).second)
                return fail("missing or multiply owned enum value");
            auto value = decodeEnumValuePayload(view.getPayload(*valueIndex), builtins, maxEntries);
            if (!value)
                return nonstd::make_unexpected(value.error());
            maxEntries -= value->common.attributes.size() + value->portBackrefs.size();
            if (value->declaration != localReference(ObjectId{record.id}) ||
                value->declaredType == payload->sharedType)
                return fail("enum value declaration or embedded identity mismatch");
            auto typeIndex = find(value->declaredType, RecordKind::DeclaredType);
            if (!typeIndex)
                return fail("enum value has no embedded declared type");
            auto type = decodeDeclaredTypePayload(view.getPayload(*typeIndex), builtins);
            if (!type)
                return nonstd::make_unexpected(type.error());
            if (type->parent != localReference(id) || !type->hasLink ||
                type->link != localReference(payload->sharedType))
                return fail("enum value embedded type does not link to its shared type");
        }
        result.push_back({ObjectId{record.id}, i, std::move(*payload)});
    }
    // Values with null / provider declarations need no local descriptor. Every
    // local declaration reference must have been claimed by exactly that owner.
    for (size_t i = 0; i < records.size(); i++) {
        auto& record = records[i];
        if (record.kind != uint32_t(RecordKind::EnumValue) || owners.contains(record.id))
            continue;
        if (!maxEntries)
            return fail("enum value edge limit exceeded");
        maxEntries--;
        auto value = decodeEnumValuePayload(view.getPayload(i), builtins, maxEntries);
        if (!value)
            return nonstd::make_unexpected(value.error());
        maxEntries -= value->common.attributes.size() + value->portBackrefs.size();
        if (value->declaration.tag == ReferenceTag::Local)
            return fail("enum value is absent from its local declaration");
    }
    return result;
}

} // namespace slang::serialization::detail
