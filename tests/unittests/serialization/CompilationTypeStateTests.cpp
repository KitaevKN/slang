// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationTypeState.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation nominal type counters retain independent allocation sequences", "[slcu]") {
    for (auto value : {CompilationTypeState{}, CompilationTypeState{7, 42, uint32_t(INT_MAX)}}) {
        auto bytes = encodeCompilationTypes(value);
        REQUIRE(bytes);
        CHECK(bytes->size() == 16);
        CHECK(validateCompilationTypePayload(*bytes));
        auto decoded = decodeCompilationTypes(*bytes);
        REQUIRE(decoded);
        CHECK(*decoded == value);
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateCompilationTypePayload(std::span(*bytes).first(size)));
        for (size_t i = 12; i < 16; i++) {
            auto invalid = *bytes;
            invalid[i] = byte{1};
            CHECK_FALSE(decodeCompilationTypes(invalid));
        }
        bytes->push_back(byte{0});
        CHECK_FALSE(decodeCompilationTypes(*bytes));
    }
    for (unsigned field = 0; field < 3; field++) {
        CompilationTypeState value;
        auto target = field == 0   ? &value.nextEnumId
                      : field == 1 ? &value.nextStructId
                                   : &value.nextUnionId;
        for (auto invalid : {0u, uint32_t(INT_MAX) + 1, UINT32_MAX}) {
            *target = invalid;
            CHECK_FALSE(validateCompilationTypeState(value));
            CHECK_FALSE(encodeCompilationTypes(value));
        }
    }
}

TEST_CASE("Nominal identifiers are unique below their saved allocation counter", "[slcu]") {
    CHECK(validateCompilationTypeState({}, 0));
    CHECK(validateCompilationTypeState({4, 2, 3}, 3));
    CHECK_FALSE(validateCompilationTypeState({4, 2, 3}, 2));
    CHECK_FALSE(validateCompilationTypeState({1, 4, 3}, 2));
    CHECK_FALSE(validateCompilationTypeState({1, 2, 4}, 2));
    CHECK_FALSE(validateCompilationTypeState({uint32_t(INT_MAX), 1, 1}, 1'000'000));
    uint32_t ids[]{3, 1, 7};
    CHECK(validateNominalTypeIds(8, ids));
    CHECK_FALSE(validateNominalTypeIds(7, ids));
    CHECK_FALSE(validateNominalTypeIds(0, ids));
    CHECK_FALSE(validateNominalTypeIds(UINT32_MAX, ids));
    ids[2] = ids[0];
    CHECK_FALSE(validateNominalTypeIds(8, ids));
    ids[2] = 0;
    CHECK_FALSE(validateNominalTypeIds(8, ids));
    CHECK(validateNominalTypeIds(1, {}));
}
