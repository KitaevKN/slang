// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once
#include "ClassTypeRecords.h"
#include "ClassTypeSnapshot.h"
#include "SymbolCodec.h"
namespace slang::serialization::detail {
SLANG_EXPORT nonstd::expected<ClassTypePayload, std::string> captureClassType(
    const ast::Compilation& compilation, const ast::ClassType& type,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> expression,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<ClassTypeSnapshot, std::string> decodeClassTypeSnapshot(
    const ClassTypePayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> expression,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
} // namespace slang::serialization::detail
