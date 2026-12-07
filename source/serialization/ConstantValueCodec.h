// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SourceGraphCodec.h"
#include "TokenRecords.h"

#include "slang/numeric/ConstantValue.h"
#include "slang/util/Function.h"

namespace slang::serialization::detail {

// Code 2 is reserved for the existing IntegerValue record payload.
enum class ConstantKind : uint8_t {
    Invalid = 1,
    Real = 3,
    ShortReal = 4,
    Null = 5,
    Elements = 6,
    String = 7,
    Map = 8,
    Queue = 9,
    Union = 10,
    Unbounded = 11
};

struct ConstantPayload {
    ConstantKind kind = ConstantKind::Invalid;
    bool hasActiveMember = false;
    uint64_t bits = 0;
    StringId string;
    // Map: default followed by key/value pairs. Union: one contained value.
    std::vector<ValueId> children;
};

SLANG_EXPORT bool validateConstantPayload(std::span<const byte> payload);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeConstantPayload(
    const ConstantPayload& value);
SLANG_EXPORT nonstd::expected<ConstantPayload, std::string> decodeConstantPayload(
    std::span<const byte> payload, uint64_t maxChildren = 1'000'000);

// Value graph callbacks must enforce aggregate budgets and reject cyclic values.
// Integer values use the same record kind and codec as token integers.
SLANG_EXPORT nonstd::expected<OwnedRecord, std::string> encodeConstantValue(
    const ConstantValue& value, ValueId id,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue);
SLANG_EXPORT nonstd::expected<ConstantValue, std::string> decodeConstantValue(
    RecordKind kind, std::span<const byte> payload,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    function_ref<nonstd::expected<ConstantValue, std::string>(ValueId)> resolveValue,
    uint64_t maxChildren = 1'000'000, uint64_t maxStringBytes = uint64_t(1) << 30,
    bitwidth_t maxIntegerBits = 1 << 20);

} // namespace slang::serialization::detail
