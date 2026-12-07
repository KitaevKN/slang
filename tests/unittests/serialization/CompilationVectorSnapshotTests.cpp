// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationVectorState.h"
#include "Test.h"

#include "slang/ast/types/AllTypes.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation vector cache restores saved identities without allocating replacements",
          "[slcu]") {
    std::vector<uint32_t> keys;
    {
        Compilation producer;
        for (auto flags : {0, 1, 2, 3, 6, 7})
            for (auto width : {1, 19, 255})
                producer.getType(width, IntegralFlags(flags));
        auto captured = CompilationRegistrationSnapshotAccess::captureVectors(producer);
        REQUIRE(captured);
        REQUIRE(captured->entries.size() == 18);
        CHECK_FALSE(CompilationRegistrationSnapshotAccess::captureVectors(producer, 17));
        for (auto entry : captured->entries)
            keys.push_back(entry.key);
    }
    Compilation destination;
    CompilationVectorSnapshot snapshot;
    for (auto key : keys) {
        auto width = key & uint32_t(SVInt::MAX_BITS);
        auto flags = IntegralFlags(key >> SVInt::BITWIDTH_BITS);
        auto type = destination.emplace<PackedArrayType>(destination.getScalarType(flags),
                                                         ConstantRange(int32_t(width - 1), 0),
                                                         width);
        snapshot.entries.push_back({key, type});
    }
    REQUIRE(CompilationRegistrationSnapshotAccess::restoreVectors(destination, snapshot));
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreVectors(destination, snapshot));
    destination.freeze();
    for (auto entry : snapshot.entries) {
        auto width = entry.key & uint32_t(SVInt::MAX_BITS);
        auto flags = IntegralFlags(entry.key >> SVInt::BITWIDTH_BITS);
        // A cache miss asserts on the frozen compilation; successful lookup must
        // return exactly the already allocated graph object.
        CHECK(&destination.getType(width, flags) == entry.type);
    }
}

TEST_CASE("Compilation vector cache rejects mismatched entries before publication", "[slcu]") {
    Compilation compilation;
    auto type = compilation.emplace<PackedArrayType>(compilation.getScalarType(IntegralFlags{}),
                                                     ConstantRange(6, 0), 7);
    CompilationVectorSnapshot snapshot{{{7, type}, {9, type}}};
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreVectors(compilation, snapshot));
    auto empty = CompilationRegistrationSnapshotAccess::captureVectors(compilation);
    REQUIRE(empty);
    CHECK(empty->entries.empty());
    snapshot.entries.resize(1);
    snapshot.entries[0].type = nullptr;
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreVectors(compilation, snapshot));
    snapshot.entries[0].type = &compilation.getIntType();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreVectors(compilation, snapshot));
    snapshot.entries[0].type = type;
    compilation.freeze();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreVectors(compilation, snapshot));
    compilation.unfreeze();
    REQUIRE(CompilationRegistrationSnapshotAccess::restoreVectors(compilation, snapshot));
    compilation.getRoot();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::captureVectors(compilation));
}
