//------------------------------------------------------------------------------
//! @file IntegerCodec.cpp
//! @brief Portable compiled unit integer encoding
//
// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
//------------------------------------------------------------------------------
#include "slang/serialization/CompiledUnitFormat.h"

namespace slang::serialization {

namespace {

void appendInteger(std::vector<byte>& bytes, uint64_t value, size_t width) {
    for (size_t i = 0; i < width; i++) {
        bytes.push_back(byte(value & 0xff));
        value >>= 8;
    }
}

// Callers validate the complete fixed-size region before reading fields.
uint64_t readInteger(std::span<const byte> bytes, size_t offset, size_t width) {
    uint64_t result = 0;
    for (size_t i = 0; i < width; i++)
        result |= uint64_t(std::to_integer<uint8_t>(bytes[offset + i])) << (8 * i);
    return result;
}

} // namespace

std::vector<byte> encodeInteger(const SVInt& value) {
    const auto width = value.getBitWidth();
    const uint64_t wordCount = (uint64_t(width) + 63) / 64;
    std::vector<byte> result;
    result.reserve(size_t(16 + wordCount * 16));
    appendInteger(result, width, 4);
    appendInteger(result, value.isSigned() ? 1 : 0, 1);
    appendInteger(result, 1, 1);
    appendInteger(result, 0, 2);
    appendInteger(result, wordCount, 8);

    for (unsigned plane = 0; plane < 2; plane++) {
        for (uint64_t wordIndex = 0; wordIndex < wordCount; wordIndex++) {
            uint64_t word = 0;
            for (unsigned bitIndex = 0; bitIndex < 64; bitIndex++) {
                auto index = wordIndex * 64 + bitIndex;
                if (index >= width)
                    break;

                const auto bit = value[int32_t(index)];
                const bool set = plane == 0 ? bit.value == 1 || bit.value == logic_t::Z_VALUE
                                            : bit.isUnknown();
                if (set)
                    word |= uint64_t(1) << bitIndex;
            }
            appendInteger(result, word, 8);
        }
    }
    return result;
}

IntegerDecodeError validateIntegerPayload(std::span<const byte> bytes, bitwidth_t maxBits) {
    if (bytes.size() < 16)
        return IntegerDecodeError::Truncated;

    const auto width = readInteger(bytes, 0, 4);
    if (!width || width > SVInt::MAX_BITS || width > maxBits)
        return IntegerDecodeError::InvalidWidth;
    if (readInteger(bytes, 4, 1) > 1 || readInteger(bytes, 5, 1) != 1 ||
        readInteger(bytes, 6, 2) != 0)
        return IntegerDecodeError::InvalidFlags;

    const auto wordCount = readInteger(bytes, 8, 8);
    if (wordCount != (width + 63) / 64)
        return IntegerDecodeError::InvalidWordCount;

    // wordCount is now bounded by the validated runtime bit width, so this
    // multiplication and subsequent size_t conversions cannot overflow.
    const auto size = 16 + wordCount * 16;
    if (bytes.size() < size)
        return IntegerDecodeError::Truncated;
    if (bytes.size() != size)
        return IntegerDecodeError::TrailingBytes;

    const auto highOffset = size_t(16 + wordCount * 8);
    if (width % 64) {
        const auto mask = ~((uint64_t(1) << (width % 64)) - 1);
        const auto lastWord = size_t((wordCount - 1) * 8);
        if ((readInteger(bytes, 16 + lastWord, 8) & mask) ||
            (readInteger(bytes, highOffset + lastWord, 8) & mask))
            return IntegerDecodeError::NonzeroPadding;
    }

    return IntegerDecodeError::None;
}

IntegerDecodeError decodeInteger(std::span<const byte> bytes, SVInt& result, bitwidth_t maxBits) {
    auto error = validateIntegerPayload(bytes, maxBits);
    if (error != IntegerDecodeError::None)
        return error;
    const auto width = readInteger(bytes, 0, 4);
    const auto highOffset = size_t(16 + readInteger(bytes, 8, 8) * 8);
    std::vector<logic_t> digits(static_cast<size_t>(width));
    bool anyUnknown = false;
    for (size_t i = 0; i < width; i++) {
        const auto wordOffset = (i / 64) * 8;
        const auto low = (readInteger(bytes, 16 + wordOffset, 8) >> (i % 64)) & 1;
        const auto high = (readInteger(bytes, highOffset + wordOffset, 8) >> (i % 64)) & 1;
        // fromDigits expects most significant digit first.
        digits[size_t(width) - i - 1] = high ? (low ? logic_t::z : logic_t::x)
                                             : logic_t(uint8_t(low));
        anyUnknown |= high != 0;
    }
    result = SVInt::fromDigits(bitwidth_t(width), LiteralBase::Binary,
                               readInteger(bytes, 4, 1) != 0, anyUnknown, digits);
    return IntegerDecodeError::None;
}

} // namespace slang::serialization
