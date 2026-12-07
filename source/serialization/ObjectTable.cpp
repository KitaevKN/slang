// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ObjectTable.h"

namespace slang::serialization::detail {
namespace {
bool isNull(const NativeObject& object) {
    return std::visit([](auto ptr) { return ptr == nullptr; }, object);
}
} // namespace

ObjectTable::ObjectTable(uint64_t maxIdentities, std::span<const BuiltinReference> builtins) :
    maxIdentities(maxIdentities), builtins(builtins.begin(), builtins.end()) {
}

nonstd::expected<void, std::string> ObjectTable::bind(NativeObject object, Reference reference) {
    if (isNull(object) ||
        (reference.tag != ReferenceTag::Builtin && reference.tag != ReferenceTag::External) ||
        (reference.tag == ReferenceTag::Builtin &&
         !std::holds_alternative<const ast::Symbol*>(object) &&
         !std::holds_alternative<const ast::DeclaredType*>(object) &&
         !std::holds_alternative<const ast::SystemSubroutine*>(object)) ||
        !validateReference(reference, RecordDomain::Object, false, builtins))
        return nonstd::make_unexpected("invalid nonlocal object identity"s);
    if (auto it = references.find(object); it != references.end()) {
        if (it->second != reference)
            return nonstd::make_unexpected("object identity is already assigned"s);
        return {};
    }
    auto key = std::pair(uint8_t(reference.tag), reference.value);
    if (nonlocalObjects.contains(key))
        return nonstd::make_unexpected("nonlocal identity has multiple native objects"s);
    if (references.size() >= maxIdentities)
        return nonstd::make_unexpected("semantic object identity limit exceeded"s);
    references.emplace(object, reference);
    nonlocalObjects.emplace(key, object);
    return {};
}

nonstd::expected<Reference, std::string> ObjectTable::reference(NativeObject object) {
    if (isNull(object))
        return Reference{};
    if (auto it = references.find(object); it != references.end())
        return it->second;
    if (std::holds_alternative<const ast::SystemSubroutine*>(object))
        return nonstd::make_unexpected(
            "system subroutine requires builtin or provider registration"s);
    if (references.size() >= maxIdentities || objects.size() == UINT64_MAX)
        return nonstd::make_unexpected("semantic object identity limit exceeded"s);
    Reference result = localReference(ObjectId{uint64_t(objects.size()) + 1});
    references.emplace(object, result);
    objects.push_back(object);
    return result;
}

std::optional<NativeObject> ObjectTable::getObject(ObjectId id) const {
    if (!id.value || id.value > objects.size())
        return {};
    return objects[size_t(id.value - 1)];
}

} // namespace slang::serialization::detail
