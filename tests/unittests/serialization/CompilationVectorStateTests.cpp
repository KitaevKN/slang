// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationVectorState.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation vector cache records retain sorted native keys", "[slcu]") {
    CompilationVectorPayload payload;
    for (uint32_t flags : {0, 1, 2, 3, 6, 7}) {
        for (uint32_t width : {1u, 17u, uint32_t(SVInt::MAX_BITS)}) {
            auto key = width | flags << SVInt::BITWIDTH_BITS;
            REQUIRE(validateVectorTypeKey(key));
            payload.entries.push_back({key, ObjectId{payload.entries.size() + 1}});
        }
    }
    auto encoded = encodeCompilationVectors(payload);
    REQUIRE(encoded);
    CHECK(validateCompilationVectorPayload(*encoded));
    auto decoded = decodeCompilationVectors(*encoded, payload.entries.size());
    REQUIRE(decoded);
    CHECK(*decoded == payload);
    CHECK_FALSE(decodeCompilationVectors(*encoded, payload.entries.size() - 1));
    for (size_t size = 0; size < encoded->size(); size++)
        CHECK_FALSE(validateCompilationVectorPayload(std::span(*encoded).first(size)));
    for (size_t offset = 12; offset < encoded->size(); offset += 16) {
        auto invalid = *encoded;
        invalid[offset] = byte{1};
        CHECK_FALSE(decodeCompilationVectors(invalid));
    }
    encoded->push_back(byte{0});
    CHECK_FALSE(decodeCompilationVectors(*encoded));
    for (uint32_t key : {0u, 4u << 24 | 1, 5u << 24 | 17, 8u << 24 | 1, UINT32_MAX}) {
        CHECK_FALSE(validateVectorTypeKey(key));
        auto invalid = payload;
        invalid.entries.front().key = key;
        CHECK_FALSE(encodeCompilationVectors(invalid));
    }
    auto invalid = payload;
    invalid.entries[1].key = invalid.entries[0].key;
    CHECK_FALSE(encodeCompilationVectors(invalid));
    invalid = payload;
    std::swap(invalid.entries[0], invalid.entries[1]);
    CHECK_FALSE(encodeCompilationVectors(invalid));
    invalid = payload;
    invalid.entries[0].type = {};
    CHECK_FALSE(encodeCompilationVectors(invalid));
    auto empty = encodeCompilationVectors({});
    REQUIRE(empty);
    CHECK(empty->size() == 8);
    CHECK(decodeCompilationVectors(*empty, 0));
}
