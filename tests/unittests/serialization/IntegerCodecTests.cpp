// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT

#include "Test.h"

#include "slang/serialization/CompiledUnitFormat.h"

using namespace slang::serialization;

TEST_CASE("SLCU integer independent wire fixture", "[slcu]") {
    // width=4, signed, encoding=1, one word; 4'bzx01 has low=0x9, high=0xc.
    const std::vector<byte> expected = {byte{4},  byte{0}, byte{0}, byte{0}, byte{1}, byte{1},
                                        byte{0},  byte{0}, byte{1}, byte{0}, byte{0}, byte{0},
                                        byte{0},  byte{0}, byte{0}, byte{0}, byte{9}, byte{0},
                                        byte{0},  byte{0}, byte{0}, byte{0}, byte{0}, byte{0},
                                        byte{12}, byte{0}, byte{0}, byte{0}, byte{0}, byte{0},
                                        byte{0},  byte{0}};
    auto value = "4'sbzx01"_si;
    CHECK(encodeInteger(value) == expected);
    SVInt restored;
    REQUIRE(decodeInteger(expected, restored) == IntegerDecodeError::None);
    CHECK(exactlyEqual(restored, value));
    CHECK(restored.isSigned());
}

TEST_CASE("SLCU integers preserve word boundaries and four-state values", "[slcu]") {
    for (bitwidth_t width : {1u, 31u, 32u, 63u, 64u, 65u, 128u, 257u}) {
        for (bool sign : {false, true}) {
            for (auto bit : {logic_t(0), logic_t(1), logic_t::x, logic_t::z}) {
                SVInt value(width, 0, sign);
                for (bitwidth_t i = 0; i < width; i += 3)
                    value.set(int32_t(i), int32_t(i), SVInt(bit));
                value.set(int32_t(width - 1), int32_t(width - 1), SVInt(bit));
                const auto bytes = encodeInteger(value);
                SVInt restored;
                REQUIRE(decodeInteger(bytes, restored) == IntegerDecodeError::None);
                CHECK(restored.getBitWidth() == width);
                CHECK(restored.isSigned() == sign);
                CHECK(exactlyEqual(restored, value));
            }
        }
    }
}

TEST_CASE("SLCU integer rejects malformed payloads before modifying output", "[slcu]") {
    auto bytes = encodeInteger("65'sbzx01"_si);
    const auto original = bytes;
    SVInt restored(42);
    auto checkError = [&](IntegerDecodeError error) {
        CHECK(decodeInteger(bytes, restored) == error);
        CHECK(exactlyEqual(restored, SVInt(42)));
        bytes = original;
    };

    for (size_t size = 0; size < original.size(); size++) {
        bytes.resize(size);
        checkError(IntegerDecodeError::Truncated);
    }
    bytes[0] = byte{0};
    checkError(IntegerDecodeError::InvalidWidth);
    bytes[3] = byte{255};
    checkError(IntegerDecodeError::InvalidWidth);
    bytes[4] = byte{2};
    checkError(IntegerDecodeError::InvalidFlags);
    bytes[5] = byte{0};
    checkError(IntegerDecodeError::InvalidFlags);
    bytes[6] = byte{1};
    checkError(IntegerDecodeError::InvalidFlags);
    bytes[15] = byte{255};
    checkError(IntegerDecodeError::InvalidWordCount);
    bytes[24] = byte{2};
    checkError(IntegerDecodeError::NonzeroPadding);
    bytes[40] = byte{2};
    checkError(IntegerDecodeError::NonzeroPadding);
    bytes.push_back(byte{0});
    checkError(IntegerDecodeError::TrailingBytes);
    CHECK(decodeInteger(bytes, restored, 64) == IntegerDecodeError::InvalidWidth);
    CHECK(exactlyEqual(restored, SVInt(42)));
}

TEST_CASE("SLCU integer bounded malformed-input smoke", "[slcu]") {
    uint32_t state = 0x51c01234;
    auto next = [&] {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    };
    for (unsigned iteration = 0; iteration < 4096; iteration++) {
        auto bytes = encodeInteger("128'sh0123456789abcdefxz"_si);
        for (unsigned mutation = 0; mutation < 3; mutation++) {
            auto index = next() % bytes.size();
            bytes[index] = byte(next() & 255);
        }
        SVInt result(42);
        auto error = decodeInteger(bytes, result, 256);
        if (error == IntegerDecodeError::None)
            CHECK(encodeInteger(result) == bytes);
        else
            CHECK(exactlyEqual(result, SVInt(42)));
    }
}

TEST_CASE("SLCU decoded integer owns its storage", "[slcu]") {
    SVInt restored;
    {
        auto bytes = encodeInteger("257'sh123456789abcdefxz"_si);
        REQUIRE(decodeInteger(bytes, restored) == IntegerDecodeError::None);
        std::fill(bytes.begin(), bytes.end(), byte{255});
    }
    CHECK(exactlyEqual(restored, "257'sh123456789abcdefxz"_si));
    CHECK(restored.isSigned());
}
