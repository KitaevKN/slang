// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"
#include "TokenRecords.h"

namespace slang::serialization::detail {

struct DefinitionRegistryPayload {
    struct Name {
        StringId name;
        Reference scope; // Null is the root index, not a missing parent.
        bool hasNestedDefinition = false;
        std::vector<ObjectId> definitions;
        bool operator==(const Name&) const = default;
    };
    struct Syntax {
        SyntaxId syntax;
        Reference scope;
        ObjectId definition;
        bool operator==(const Syntax&) const = default;
    };
    std::vector<ObjectId> ownedDefinitions;
    std::vector<Name> names;
    std::vector<Syntax> syntax;
    bool operator==(const DefinitionRegistryPayload&) const = default;
};

SLANG_EXPORT bool validateDefinitionRegistryPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateDefinitionRegistryState(const DefinitionRegistryPayload& value,
                                                  std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeDefinitionRegistryPayload(
    const DefinitionRegistryPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<DefinitionRegistryPayload, std::string>
decodeDefinitionRegistryPayload(std::span<const byte> bytes,
                                std::span<const BuiltinReference> builtins = {},
                                uint64_t maxEntries = 8'000'000,
                                uint64_t maxBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
