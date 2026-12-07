// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once
#include "SymbolRecords.h"
namespace slang::serialization::detail {
struct ClassTypePayload {
    SymbolPayload common;
    Reference canonical, genericClass, thisVar, baseClass, baseConstructor, firstForward;
    Reference baseConstructorCall;
    uint32_t flags = 0;
    uint32_t specializationDepth = 0;
    uint32_t headerIndex = 0;
    uint64_t cachedBitstreamWidth = 0;
    std::vector<Reference> genericParameters, implementsIfaces, declaredIfaces;
};
SLANG_EXPORT bool validateClassTypePayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateClassTypeState(const ClassTypePayload& value,
                                         std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeClassTypePayload(
    const ClassTypePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ClassTypePayload, std::string> decodeClassTypePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);
} // namespace slang::serialization::detail
