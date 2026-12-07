// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"

namespace slang::ast {
class Type;
}

namespace slang::serialization::detail {

struct CompilationVectorSnapshot {
    struct Entry {
        uint32_t key;
        const ast::Type* type;
    };
    std::vector<Entry> entries;
};

struct CompilationVectorPayload {
    struct Entry {
        uint32_t key;
        ObjectId type;
        bool operator==(const Entry&) const = default;
    };
    // The native key packs width and scalar flags; entries are strictly ordered.
    // Cached types belong to this compilation and have local object identities.
    std::vector<Entry> entries;
    bool operator==(const CompilationVectorPayload&) const = default;
};

SLANG_EXPORT bool validateVectorTypeKey(uint32_t key);
SLANG_EXPORT bool validateCompilationVectorPayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeCompilationVectors(
    const CompilationVectorPayload& value);
SLANG_EXPORT nonstd::expected<CompilationVectorPayload, std::string> decodeCompilationVectors(
    std::span<const byte> bytes, uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
