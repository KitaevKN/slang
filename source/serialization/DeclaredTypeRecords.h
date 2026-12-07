// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "EnumGraph.h"
#include "RecordReader.h"
#include "References.h"
#include "TokenRecords.h"

namespace slang::serialization::detail {

struct DeclaredTypePayload {
    enum class InitializerState : uint8_t { Unresolved = 1, Absent = 2, Expression = 3 };
    uint32_t flags = 0;
    uint32_t overrideIndex = 0;
    bool hasLink = false;
    InitializerState initializerState = InitializerState::Unresolved;
    Reference parent;
    Reference type;
    Reference link;
    Reference initializer;
    Reference dimensions;
    SyntaxId typeSyntax;
    SyntaxId initializerSyntax;
    LocationId initializerLocation;
    bool operator==(const DeclaredTypePayload&) const = default;
};

// Declared type flags have explicit wire bits 0..19, in the schema's listed order.
// This fixed-size payload never includes native pointers or sentinel bit patterns.
SLANG_EXPORT bool validateDeclaredTypePayload(std::span<const byte> payload);
SLANG_EXPORT bool validateDeclaredTypeState(const DeclaredTypePayload& value,
                                            std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeDeclaredTypePayload(
    const DeclaredTypePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<DeclaredTypePayload, std::string> decodeDeclaredTypePayload(
    std::span<const byte> payload, std::span<const BuiltinReference> builtins = {});

// Check local link targets and the dependency chains actually followed by getType:
// a saved cached type terminates resolution, even if its dormant link is retained.
// Builtin links require a typed receiving catalogue; external links require provider validation.
// Other object edges and embedded ownership are validated separately; no native type is resolved by
// this pass.
SLANG_EXPORT nonstd::expected<void, std::string> validateDeclaredTypeLinks(
    const RecordTableView& view, std::span<const BuiltinReference> builtins = {},
    uint64_t maxTypes = 1'000'000, uint64_t maxDepth = 1024);

struct DeclaredTypeOwnerGroup {
    ObjectId owner;
    ObjectId declaredType;
    size_t ownerRecord;
    size_t declaredTypeRecord;
    ObjectId enumDeclaration{};
};

// Validate both directions of embedded identity for Variable, FormalArgument, Net, NetType,
// ParameterSymbol, TypeAlias and TypeParameter before allocation. Type parameters must own distinct
// local aliases whose embedded types retain a link to the parameter target, even when cached. A
// second DeclaredType cannot claim the same parent except a validated shared enum type. Additional
// concrete owner kinds must be added
// alongside their codecs; this is not complete graph validation and does not resolve any native
// types.
SLANG_EXPORT nonstd::expected<std::vector<DeclaredTypeOwnerGroup>, std::string>
indexDeclaredTypeOwners(const RecordTableView& view,
                        std::span<const BuiltinReference> builtins = {},
                        uint64_t maxOwners = 1'000'000, uint64_t maxEntries = 8'000'000,
                        std::vector<EnumDeclarationRecordGroup>* enumDeclarations = nullptr);

} // namespace slang::serialization::detail
