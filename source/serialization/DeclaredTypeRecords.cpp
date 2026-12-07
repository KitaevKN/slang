// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DeclaredTypeRecords.h"

#include "ClassPropertyRecords.h"
#include "EnumRecords.h"
#include "FieldRecords.h"
#include "FormalArgumentRecords.h"
#include "MethodPrototypeRecords.h"
#include "NetRecords.h"
#include "NetTypeRecords.h"
#include "ParameterSymbolRecords.h"
#include "PatternVarRecords.h"
#include "RecordIO.h"
#include "SlcuRecordKind.h"
#include "SubroutineRecords.h"
#include "TypeAliasRecords.h"
#include "TypeParameterRecords.h"
#include "VariableRecords.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {
namespace {
bool validState(const DeclaredTypePayload& value) {
    if (value.flags >= (1u << 20) || value.overrideIndex >= (1u << 30) ||
        value.parent.tag != ReferenceTag::Local ||
        (value.hasLink ? value.typeSyntax.value != 0 || value.link.tag == ReferenceTag::Null
                       : value.link.tag != ReferenceTag::Null) ||
        value.initializer.tag == ReferenceTag::Builtin ||
        value.dimensions.tag == ReferenceTag::Builtin)
        return false;
    switch (value.initializerState) {
        case DeclaredTypePayload::InitializerState::Unresolved:
        case DeclaredTypePayload::InitializerState::Absent:
            return value.initializer.tag == ReferenceTag::Null;
        case DeclaredTypePayload::InitializerState::Expression:
            return value.initializer.tag != ReferenceTag::Null;
        default:
            return false;
    }
}

bool readPayload(std::span<const byte> bytes, DeclaredTypePayload& value) {
    BinaryReader reader(bytes);
    uint64_t flags, index, state;
    if (!reader.read(flags, 4) || !reader.read(index, 4) || !readBool(reader, value.hasLink) ||
        !reader.read(state, 1) || !reader.readZeros(6) ||
        !readReferenceShape(reader, value.parent, RecordDomain::Object, false) ||
        !readReferenceShape(reader, value.type, RecordDomain::Object, true) ||
        !readReferenceShape(reader, value.link, RecordDomain::Object, true) ||
        !readReferenceShape(reader, value.initializer, RecordDomain::Object, true) ||
        !readReferenceShape(reader, value.dimensions, RecordDomain::Object, true) ||
        !readId(reader, value.typeSyntax, true) || !readId(reader, value.initializerSyntax, true) ||
        !readId(reader, value.initializerLocation, true) || reader.remaining())
        return false;
    value.flags = uint32_t(flags);
    value.overrideIndex = uint32_t(index);
    value.initializerState = DeclaredTypePayload::InitializerState(state);
    return validState(value);
}
} // namespace

bool validateDeclaredTypePayload(std::span<const byte> payload) {
    DeclaredTypePayload value;
    return readPayload(payload, value);
}

bool validateDeclaredTypeState(const DeclaredTypePayload& value,
                               std::span<const BuiltinReference> builtins) {
    if (!validState(value))
        return false;
    for (auto ref :
         {&value.parent, &value.type, &value.link, &value.initializer, &value.dimensions}) {
        if (!validateReference(*ref, RecordDomain::Object, ref != &value.parent, builtins))
            return false;
    }
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeDeclaredTypePayload(
    const DeclaredTypePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateDeclaredTypeState(value, builtins))
        return nonstd::make_unexpected("invalid declared type payload state"s);
    std::vector<byte> bytes;
    bytes.reserve(120);
    appendInteger(bytes, value.flags, 4);
    appendInteger(bytes, value.overrideIndex, 4);
    appendInteger(bytes, value.hasLink, 1);
    appendInteger(bytes, uint8_t(value.initializerState), 1);
    appendInteger(bytes, 0, 6);
    for (auto ref :
         {&value.parent, &value.type, &value.link, &value.initializer, &value.dimensions}) {
        auto encoded = encodeReference(*ref, RecordDomain::Object, ref != &value.parent, builtins);
        if (!encoded)
            return nonstd::make_unexpected(encoded.error());
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    writeId(bytes, value.typeSyntax);
    writeId(bytes, value.initializerSyntax);
    writeId(bytes, value.initializerLocation);
    return bytes;
}

nonstd::expected<DeclaredTypePayload, std::string> decodeDeclaredTypePayload(
    std::span<const byte> payload, std::span<const BuiltinReference> builtins) {
    DeclaredTypePayload value;
    if (!readPayload(payload, value))
        return nonstd::make_unexpected("invalid declared type payload framing or state"s);
    for (auto ref :
         {&value.parent, &value.type, &value.link, &value.initializer, &value.dimensions}) {
        if (!validateReference(*ref, RecordDomain::Object, ref != &value.parent, builtins))
            return nonstd::make_unexpected("unregistered declared type reference"s);
    }
    return value;
}

nonstd::expected<void, std::string> validateDeclaredTypeLinks(
    const RecordTableView& view, std::span<const BuiltinReference> builtins, uint64_t maxTypes,
    uint64_t maxDepth) {
    struct Node {
        uint64_t id;
        Reference link;
        bool cached;
        size_t next = SIZE_MAX;
        uint64_t depth = 0;
        uint8_t state = 0;
    };
    std::vector<Node> nodes;
    flat_hash_map<uint64_t, size_t> indices;
    auto records = view.getRecords();
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].kind != uint32_t(RecordKind::DeclaredType))
            continue;
        if (nodes.size() >= maxTypes)
            return nonstd::make_unexpected("declared type count limit exceeded"s);
        auto value = decodeDeclaredTypePayload(view.getPayload(i), builtins);
        if (!value)
            return nonstd::make_unexpected(value.error());
        indices.emplace(records[i].id, nodes.size());
        nodes.push_back({records[i].id, value->link, value->type.tag != ReferenceTag::Null});
    }
    for (auto& node : nodes) {
        if (node.link.tag != ReferenceTag::Local)
            continue;
        auto target = indices.find(node.link.value);
        if (target == indices.end())
            return nonstd::make_unexpected(
                "declared type link target is not a DeclaredType record"s);
        if (node.link.value == node.id)
            return nonstd::make_unexpected("declared type cannot link to itself"s);
        if (!node.cached)
            node.next = target->second;
    }
    std::vector<size_t> path;
    for (size_t start = 0; start < nodes.size(); start++) {
        if (nodes[start].state == 2)
            continue;
        size_t current = start;
        while (current != SIZE_MAX && nodes[current].state == 0) {
            if (path.size() >= maxDepth)
                return nonstd::make_unexpected("declared type link depth limit exceeded"s);
            path.push_back(current);
            nodes[current].state = 1;
            current = nodes[current].next;
        }
        if (current != SIZE_MAX && nodes[current].state == 1)
            return nonstd::make_unexpected("cycle in unresolved declared type links"s);
        uint64_t depth = current == SIZE_MAX ? 0 : nodes[current].depth;
        for (auto it = path.rbegin(); it != path.rend(); ++it) {
            if (depth >= maxDepth)
                return nonstd::make_unexpected("declared type link depth limit exceeded"s);
            nodes[*it].depth = ++depth;
            nodes[*it].state = 2;
        }
        path.clear();
    }
    return {};
}

nonstd::expected<std::vector<DeclaredTypeOwnerGroup>, std::string> indexDeclaredTypeOwners(
    const RecordTableView& view, std::span<const BuiltinReference> builtins, uint64_t maxOwners,
    uint64_t maxEntries, std::vector<EnumDeclarationRecordGroup>* enumDeclarations) {
    std::vector<DeclaredTypeOwnerGroup> result;
    flat_hash_map<uint64_t, uint64_t> owners;
    flat_hash_map<uint64_t, uint64_t> parameterAliases;
    auto records = view.getRecords();
    for (size_t i = 0; i < records.size(); i++) {
        auto& record = records[i];
        ObjectId declaredType;
        if (record.kind != uint32_t(RecordKind::Variable) &&
            record.kind != uint32_t(RecordKind::FormalArgument) &&
            record.kind != uint32_t(RecordKind::ClassProperty) &&
            record.kind != uint32_t(RecordKind::Field) &&
            record.kind != uint32_t(RecordKind::PatternVar) &&
            record.kind != uint32_t(RecordKind::Subroutine) &&
            record.kind != uint32_t(RecordKind::MethodPrototype) &&
            record.kind != uint32_t(RecordKind::ParameterSymbol) &&
            record.kind != uint32_t(RecordKind::EnumValue) &&
            record.kind != uint32_t(RecordKind::TypeAlias) &&
            record.kind != uint32_t(RecordKind::TypeParameter) &&
            record.kind != uint32_t(RecordKind::Net) &&
            record.kind != uint32_t(RecordKind::NetType))
            continue;
        if (result.size() >= maxOwners)
            return nonstd::make_unexpected("declared type owner identity limit exceeded"s);
        auto getType = [&](auto payload) -> nonstd::expected<void, std::string> {
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            maxEntries -= payload->common.attributes.size() + payload->portBackrefs.size();
            declaredType = payload->declaredType;
            return {};
        };
        nonstd::expected<void, std::string> status;
        switch (RecordKind(record.kind)) {
            case RecordKind::MethodPrototype: {
                auto payload = decodeMethodPrototypePayload(view.getPayload(i), builtins,
                                                            maxEntries);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                maxEntries -= payload->common.attributes.size() + payload->arguments.size() +
                              payload->externImplementations.size();
                declaredType = payload->declaredType;
                break;
            }
            case RecordKind::Subroutine: {
                auto payload = decodeSubroutinePayload(view.getPayload(i), builtins, maxEntries);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                maxEntries -= payload->common.attributes.size() + payload->arguments.size() +
                              payload->blocks.size();
                declaredType = payload->declaredType;
                break;
            }
            case RecordKind::TypeParameter: {
                auto payload = decodeTypeParameterPayload(view.getPayload(i), maxEntries);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                maxEntries -= payload->common.attributes.size();
                declaredType = payload->targetType;
                if (!parameterAliases.emplace(payload->typeAlias.value, declaredType.value).second)
                    return nonstd::make_unexpected("type parameters share an internal alias"s);
                break;
            }
            case RecordKind::TypeAlias: {
                auto payload = decodeTypeAliasPayload(view.getPayload(i), builtins, maxEntries);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                maxEntries -= payload->common.attributes.size();
                declaredType = payload->targetType;
                break;
            }
            case RecordKind::NetType: {
                auto payload = decodeNetTypePayload(view.getPayload(i), builtins, maxEntries);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                maxEntries -= payload->common.attributes.size();
                declaredType = payload->declaredType;
                break;
            }
            case RecordKind::Net:
                status = getType(decodeNetPayload(view.getPayload(i), builtins, maxEntries));
                break;
            case RecordKind::ClassProperty:
                status = getType(
                    decodeClassPropertyPayload(view.getPayload(i), builtins, maxEntries));
                break;
            case RecordKind::PatternVar:
                status = getType(decodePatternVarPayload(view.getPayload(i), builtins, maxEntries));
                break;
            case RecordKind::Field:
                status = getType(decodeFieldPayload(view.getPayload(i), builtins, maxEntries));
                break;
            case RecordKind::FormalArgument:
                status = getType(
                    decodeFormalArgumentPayload(view.getPayload(i), builtins, maxEntries));
                break;
            case RecordKind::Variable:
                status = getType(decodeVariablePayload(view.getPayload(i), builtins, maxEntries));
                break;
            case RecordKind::EnumValue:
                status = getType(decodeEnumValuePayload(view.getPayload(i), builtins, maxEntries));
                break;
            case RecordKind::ParameterSymbol:
                status = getType(
                    decodeParameterSymbolPayload(view.getPayload(i), builtins, maxEntries));
                break;
            default:
                continue;
        }
        if (!status)
            return nonstd::make_unexpected(status.error());
        auto typeIndex = view.find(RecordDomain::Object, declaredType.value);
        if (!typeIndex || records[*typeIndex].kind != uint32_t(RecordKind::DeclaredType))
            return nonstd::make_unexpected("symbol embedded type is not a DeclaredType record"s);
        auto type = decodeDeclaredTypePayload(view.getPayload(*typeIndex), builtins);
        if (!type)
            return nonstd::make_unexpected(type.error());
        if (type->parent != localReference(ObjectId{record.id}))
            return nonstd::make_unexpected("symbol embedded type has a different parent"s);
        owners.emplace(record.id, declaredType.value);
        result.push_back({ObjectId{record.id}, declaredType, i, *typeIndex});
    }
    for (auto [aliasId, parameterType] : parameterAliases) {
        auto aliasIndex = view.find(RecordDomain::Object, aliasId);
        if (!aliasIndex || records[*aliasIndex].kind != uint32_t(RecordKind::TypeAlias))
            return nonstd::make_unexpected("type parameter alias is not a local TypeAlias record"s);
        // Every alias was indexed above, including the reverse embedded owner link.
        auto aliasType = owners.find(aliasId);
        SLANG_ASSERT(aliasType != owners.end());
        auto typeIndex = view.find(RecordDomain::Object, aliasType->second);
        SLANG_ASSERT(typeIndex);
        auto type = decodeDeclaredTypePayload(view.getPayload(*typeIndex), builtins);
        if (!type)
            return nonstd::make_unexpected(type.error());
        if (!type->hasLink || type->link != localReference(ObjectId{parameterType}))
            return nonstd::make_unexpected("type parameter alias has an incorrect target link"s);
    }
    auto enums = indexEnumDeclarations(view, builtins, maxOwners, maxEntries);
    if (!enums)
        return nonstd::make_unexpected(enums.error());
    flat_hash_set<uint64_t> sharedTypes;
    for (auto& group : *enums) {
        auto typeId = group.payload.sharedType;
        if (!typeId.value)
            continue;
        if (result.size() >= maxOwners)
            return nonstd::make_unexpected("declared type owner identity limit exceeded"s);
        auto parent = group.payload.values.front();
        auto owner = owners.find(parent.value);
        if (owner == owners.end() || owner->second == typeId.value)
            return nonstd::make_unexpected(
                "shared enum type is not distinct from its embedded type"s);
        sharedTypes.emplace(typeId.value);
        result.push_back({parent, typeId, *view.find(RecordDomain::Object, parent.value),
                          *view.find(RecordDomain::Object, typeId.value), group.id});
    }
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].kind != uint32_t(RecordKind::DeclaredType) ||
            sharedTypes.contains(records[i].id))
            continue;
        auto type = decodeDeclaredTypePayload(view.getPayload(i), builtins);
        if (!type)
            return nonstd::make_unexpected(type.error());
        auto owner = owners.find(type->parent.value);
        if (owner != owners.end() && owner->second != records[i].id)
            return nonstd::make_unexpected("multiple declared types claim one symbol"s);
    }
    if (enumDeclarations)
        *enumDeclarations = std::move(*enums);
    return result;
}

} // namespace slang::serialization::detail
