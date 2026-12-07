// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ParameterRecords.h"

#include "slang/numeric/Time.h"

namespace slang::serialization::detail {

struct BindPayload {
    SyntaxId syntax;
    SyntaxId configRule;
    SyntaxId configBlock;
    SyntaxId instantiationDefinition;
    bool isNewConfigRoot = false;
    std::vector<Reference> libraries;
    bool operator==(const BindPayload&) const = default;
};

struct DefinitionPayload {
    SymbolPayload common;
    Reference parent;
    Reference defaultNetType;
    Reference library;
    Reference syntaxTree;
    uint32_t index = 0;
    uint32_t kind = 0;
    uint32_t lifetime = 0;
    uint32_t unconnectedDrive = 0;
    bool cellDefine = false;
    bool hasNonAnsiPorts = false;
    std::optional<TimeScale> timeScale;
    SyntaxId portList;
    SyntaxId externHeader;
    std::vector<ParameterPayload> parameters;
    std::vector<StringId> modports;
    std::vector<BindPayload> binds;
    bool operator==(const DefinitionPayload&) const = default;
};

SLANG_EXPORT bool validateDefinitionPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateDefinitionState(const DefinitionPayload& value,
                                          std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeDefinitionPayload(
    const DefinitionPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<DefinitionPayload, std::string> decodeDefinitionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
