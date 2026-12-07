// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <span>
#include <vector>

#include "slang/util/Util.h"

namespace slang::serialization::detail {

/// Checked little-endian reads. A failed operation does not advance the cursor.
class BinaryReader {
public:
    explicit BinaryReader(std::span<const byte> bytes) : bytes(bytes) {}

    bool read(uint64_t& value, size_t width) {
        if (width > 8 || width > remaining())
            return false;
        value = 0;
        for (size_t i = 0; i < width; i++)
            value |= uint64_t(std::to_integer<uint8_t>(bytes[offset + i])) << (8 * i);
        offset += width;
        return true;
    }

    bool readBytes(uint64_t size, std::span<const byte>& result) {
        if (size > remaining())
            return false;
        result = bytes.subspan(offset, size_t(size));
        offset += size_t(size);
        return true;
    }

    bool readZeros(uint64_t size) {
        if (size > remaining())
            return false;
        for (size_t i = 0; i < size; i++) {
            if (bytes[offset + i] != byte{0})
                return false;
        }
        offset += size_t(size);
        return true;
    }

    size_t position() const { return offset; }
    size_t remaining() const { return bytes.size() - offset; }

private:
    std::span<const byte> bytes;
    size_t offset = 0;
};

inline void appendInteger(std::vector<byte>& bytes, uint64_t value, size_t width) {
    SLANG_ASSERT(width <= 8);
    for (size_t i = 0; i < width; i++) {
        bytes.push_back(byte(value & 0xff));
        value >>= 8;
    }
}

} // namespace slang::serialization::detail
