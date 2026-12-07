// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"

namespace slang::ast {
struct EnumDeclaration;
}

namespace slang::serialization::detail {

struct CompilationEnumSnapshot {
    // Ordered for deterministic root discovery. The native index itself is keyed
    // by (syntax, scope); its bucket order is never persisted.
    std::vector<const ast::EnumDeclaration*> declarations;
};

struct CompilationEnumPayload {
    // Sorted, unique local descriptor identities. Every local descriptor must be
    // present; scope and syntax keys are the descriptor's already restored fields.
    std::vector<ObjectId> declarations;
};

SLANG_EXPORT bool validateCompilationEnumPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeCompilationEnums(
    const CompilationEnumPayload& value);
SLANG_EXPORT nonstd::expected<CompilationEnumPayload, std::string> decodeCompilationEnums(
    std::span<const byte> bytes, uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
