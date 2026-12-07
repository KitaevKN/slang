// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ScopeRecords.h"
#include "TokenRecords.h"

#include "slang/ast/SemanticFacts.h"
#include "slang/numeric/Time.h"

namespace slang::serialization::detail {

struct RegistrationPayload {
    struct Metadata {
        SyntaxId syntax;
        Reference tree;
        Reference defaultNetType;
        std::optional<TimeScale> timeScale;
        ast::UnconnectedDrive unconnectedDrive = ast::UnconnectedDrive::None;
        bool cellDefine = false;
        bool operator==(const Metadata&) const = default;
    };
    ScopePayload root;
    std::vector<ObjectId> units;
    std::vector<ObjectId> trees;
    std::vector<ObjectId> packages;
    std::vector<LibraryId> libraries;
    std::vector<StringId> globalInstantiations;
    std::vector<Metadata> metadata;
    bool anyElemsWithTimescales = false;
    bool operator==(const RegistrationPayload&) const = default;
};

SLANG_EXPORT bool validateRegistrationPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateRegistrationState(const RegistrationPayload& value,
                                            std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeRegistrationPayload(
    const RegistrationPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<RegistrationPayload, std::string> decodeRegistrationPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 8'000'000, uint64_t maxBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
