// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationTypeState.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation type counter restoration preserves unreachable allocation gaps", "[slcu]") {
    CompilationTypeState state;
    {
        Compilation producer;
        for (unsigned i = 0; i < 7; i++)
            CHECK(producer.getNextEnumSystemId() == int(i + 1));
        for (unsigned i = 0; i < 3; i++)
            CHECK(producer.getNextStructSystemId() == int(i + 1));
        CHECK(producer.getNextUnionSystemId() == 1);
        auto captured = CompilationRegistrationSnapshotAccess::captureTypeState(producer);
        REQUIRE(captured);
        state = *captured;
        CHECK(state == CompilationTypeState{8, 4, 2});
        CHECK(CompilationRegistrationSnapshotAccess::captureTypeState(producer) == captured);
    }
    Compilation destination;
    REQUIRE(CompilationRegistrationSnapshotAccess::restoreTypeState(destination, state));
    CHECK(destination.getNextEnumSystemId() == 8);
    CHECK(destination.getNextStructSystemId() == 4);
    CHECK(destination.getNextUnionSystemId() == 2);
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreTypeState(destination, state));
    CHECK(destination.getNextEnumSystemId() == 9);
    CHECK(destination.getNextStructSystemId() == 5);
    CHECK(destination.getNextUnionSystemId() == 3);
}

TEST_CASE("Compilation type counter validation does not partially publish state", "[slcu]") {
    Compilation compilation;
    for (auto invalid : {CompilationTypeState{2, 0, 3}, CompilationTypeState{2, 3, UINT32_MAX}}) {
        CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreTypeState(compilation, invalid));
        auto state = CompilationRegistrationSnapshotAccess::captureTypeState(compilation);
        REQUIRE(state);
        CHECK(*state == CompilationTypeState{});
    }
    compilation.freeze();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreTypeState(compilation, {2, 3, 4}));
    compilation.unfreeze();
    REQUIRE(CompilationRegistrationSnapshotAccess::restoreTypeState(compilation, {2, 3, 4}));
    auto state = CompilationRegistrationSnapshotAccess::captureTypeState(compilation);
    REQUIRE(state);
    CHECK(*state == CompilationTypeState{2, 3, 4});
    compilation.getRoot();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::captureTypeState(compilation));
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreTypeState(compilation, {2, 3, 4}));
}
