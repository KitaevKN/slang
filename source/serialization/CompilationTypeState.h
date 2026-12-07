// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"

namespace slang::serialization::detail {

// Native nominal identifiers are independent of wire ObjectIds. Retain the next
// unused identifier even when earlier allocated types are no longer reachable.
struct CompilationTypeState {
    uint32_t nextEnumId = 1;
    uint32_t nextStructId = 1;
    uint32_t nextUnionId = 1;
    bool operator==(const CompilationTypeState&) const = default;
};

SLANG_EXPORT bool validateCompilationTypeState(const CompilationTypeState& value,
                                               uint32_t maxNominalIds = UINT32_MAX);
SLANG_EXPORT bool validateNominalTypeIds(uint32_t nextId, std::span<const uint32_t> ids);
SLANG_EXPORT bool validateCompilationTypePayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeCompilationTypes(
    const CompilationTypeState& value);
SLANG_EXPORT nonstd::expected<CompilationTypeState, std::string> decodeCompilationTypes(
    std::span<const byte> bytes);

} // namespace slang::serialization::detail
