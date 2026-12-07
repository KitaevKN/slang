// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/NamedValueSnapshot.h"
#include "Test.h"

#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Named value snapshot restores its symbol without resolving the declaration", "[slcu]") {
    NamedValueSnapshot snapshot;
    {
        Compilation producer;
        auto variable = producer.emplace<VariableSymbol>("value", SourceLocation{},
                                                         VariableLifetime::Static);
        variable->getDeclaredType()->setType(producer.getIntType());
        auto expression = producer.emplace<NamedValueExpression>(*variable, SourceRange{});
        auto captured = NamedValueSnapshotAccess::capture(producer, *expression);
        REQUIRE(captured);
        snapshot = std::move(*captured);
        CHECK(snapshot.symbol == variable);
    }
    Compilation destination;
    auto variable = destination.emplace<VariableSymbol>("value", SourceLocation{},
                                                        VariableLifetime::Static);
    snapshot.common.type = &destination.getIntType();
    snapshot.symbol = variable;
    auto before = DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType());
    REQUIRE(before);
    REQUIRE(before->type == nullptr);
    auto expression = NamedValueSnapshotAccess::restore(destination, snapshot);
    REQUIRE(expression);
    CHECK(&(*expression)->symbol == variable);
    CHECK((*expression)->type == &destination.getIntType());
    auto after = DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType());
    REQUIRE(after);
    CHECK(after->type == nullptr);
    CHECK(after->initializerState == before->initializerState);
    CHECK(after->flags == before->flags);
    auto invalid = snapshot;
    invalid.symbol = nullptr;
    CHECK_FALSE(NamedValueSnapshotAccess::restore(destination, invalid));
    invalid = snapshot;
    invalid.common.kind = ExpressionKind::Invalid;
    CHECK_FALSE(NamedValueSnapshotAccess::restore(destination, invalid));
    destination.freeze();
    CHECK_FALSE(NamedValueSnapshotAccess::restore(destination, snapshot));
}
