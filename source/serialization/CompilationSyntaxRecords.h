// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"
#include "TokenRecords.h"

namespace slang::serialization::detail {

struct CompilationSyntaxPayload {
    struct ExternDefinition {
        StringId name;
        Reference scope;
        SyntaxId syntax;
        bool operator==(const ExternDefinition&) const = default;
    };
    struct OutOfBlockDeclaration {
        StringId className;
        StringId declName;
        Reference scope;
        SyntaxId syntax;
        SyntaxId name;
        uint32_t index = 0;
        bool used = false;
        bool operator==(const OutOfBlockDeclaration&) const = default;
    };
    struct ReferenceUsage {
        SyntaxId syntax;
        bool read = false;
        bool written = false;
        bool operator==(const ReferenceUsage&) const = default;
    };
    std::vector<ExternDefinition> externDefinitions;
    std::vector<OutOfBlockDeclaration> outOfBlockDeclarations;
    std::vector<ReferenceUsage> referenceUsage;
    bool operator==(const CompilationSyntaxPayload&) const = default;
};

SLANG_EXPORT bool validateCompilationSyntaxPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateCompilationSyntaxState(const CompilationSyntaxPayload& value,
                                                 std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeCompilationSyntaxPayload(
    const CompilationSyntaxPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<CompilationSyntaxPayload, std::string> decodeCompilationSyntaxPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 8'000'000, uint64_t maxBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
