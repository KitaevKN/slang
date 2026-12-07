// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "Test.h"

#include "slang/ast/ASTContext.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/AllTypes.h"

using namespace slang::serialization::detail;

#if __cpp_exceptions
TEST_CASE("Native nominal type counters reject exhaustion without signed overflow", "[slcu]") {
    Compilation compilation;
    auto last = uint32_t(INT_MAX) - 1;
    REQUIRE(
        CompilationRegistrationSnapshotAccess::restoreTypeState(compilation, {last, last, last}));
    CHECK(compilation.getNextEnumSystemId() == int(last));
    CHECK(compilation.getNextStructSystemId() == int(last));
    CHECK(compilation.getNextUnionSystemId() == int(last));
    for (unsigned attempt = 0; attempt < 2; attempt++) {
        CHECK_THROWS_AS(compilation.getNextEnumSystemId(), std::length_error);
        CHECK_THROWS_AS(compilation.getNextStructSystemId(), std::length_error);
        CHECK_THROWS_AS(compilation.getNextUnionSystemId(), std::length_error);
        auto state = CompilationRegistrationSnapshotAccess::captureTypeState(compilation);
        REQUIRE(state);
        CHECK(*state ==
              CompilationTypeState{uint32_t(INT_MAX), uint32_t(INT_MAX), uint32_t(INT_MAX)});
    }
    ASTContext context(compilation.getRootNoFinalize(), LookupLocation::max);
    CHECK_THROWS_AS(compilation.emplace<EnumType>(compilation, SourceLocation{},
                                                  compilation.getIntType(), context),
                    std::length_error);
    CHECK_THROWS_AS(compilation.emplace<PackedStructType>(compilation, false, SourceLocation{},
                                                          context),
                    std::length_error);
    CHECK_THROWS_AS(compilation.emplace<UnpackedStructType>(compilation, SourceLocation{}, context),
                    std::length_error);
    CHECK_THROWS_AS(compilation.emplace<PackedUnionType>(compilation, false, false, false,
                                                         SourceLocation{}, context),
                    std::length_error);
    CHECK_THROWS_AS(compilation.emplace<UnpackedUnionType>(compilation, false, SourceLocation{},
                                                           context),
                    std::length_error);
}
#endif
