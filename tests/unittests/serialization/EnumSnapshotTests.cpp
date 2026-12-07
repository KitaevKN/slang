// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/EnumSnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/syntax/AllSyntax.h"

TEST_CASE("Enum snapshots preserve declaration identity without resolving shared types", "[slcu]") {
    using namespace slang::serialization::detail;
    auto tree = SyntaxTree::fromText("enum { A, B = 3 } e;");
    REQUIRE(tree->diagnostics().empty());
    EnumDeclarationSnapshot declaration;
    std::vector<EnumValueSnapshot> values;
    std::vector<DeclaredTypeSnapshot> embeddedTypes;
    DeclaredTypeSnapshot sharedType;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto unit = producer.getCompilationUnits()[0];
        const EnumDeclaration* original = nullptr;
        for (auto member = unit->getFirstMember(); member; member = member->getNextSibling()) {
            auto underlying = member;
            if (underlying->kind == SymbolKind::TransparentMember)
                underlying = &underlying->as<TransparentMemberSymbol>().wrapped;
            if (underlying->kind != SymbolKind::EnumValue)
                continue;
            auto& value = underlying->as<EnumValueSymbol>();
            auto saved = EnumValueSnapshotAccess::capture(producer, value);
            REQUIRE(saved);
            CHECK(saved->value == nullptr);
            REQUIRE(saved->declaration);
            if (!original)
                original = saved->declaration;
            CHECK(saved->declaration == original);
            values.push_back(*saved);
            auto declared = DeclaredTypeSnapshotAccess::capture(*value.getDeclaredType());
            REQUIRE(declared);
            CHECK(declared->type == nullptr);
            REQUIRE(declared->hasLink);
            REQUIRE(declared->link);
            embeddedTypes.push_back(*declared);
        }
        REQUIRE(values.size() == 2);
        CHECK(values[0].common.name == "A");
        CHECK(values[1].common.name == "B");
        CHECK(embeddedTypes[0].link == embeddedTypes[1].link);
        auto saved = EnumDeclarationSnapshotAccess::capture(producer, *original);
        REQUIRE(saved);
        declaration = *saved;
        REQUIRE(declaration.values.size() == 2);
        auto shared = DeclaredTypeSnapshotAccess::capture(*embeddedTypes[0].link);
        REQUIRE(shared);
        sharedType = *shared;
        CHECK(sharedType.parent == declaration.values[0]);
        CHECK(sharedType.type == nullptr);
        CHECK(sharedType.typeSyntax == declaration.syntax);
        CHECK_FALSE(sharedType.hasLink);
        CHECK_FALSE(producer.isFinalized());
    }

    Compilation receiver;
    auto unit = CompilationUnitSnapshotAccess::restore(receiver, receiver.getDefaultLibrary(), {});
    REQUIRE(unit);
    auto restoredDeclaration = EnumDeclarationSnapshotAccess::allocate(receiver,
                                                                       *declaration.syntax, **unit);
    REQUIRE(restoredDeclaration);
    declaration.scope = *unit;
    declaration.values.clear();
    for (auto& saved : values) {
        saved.declaration = *restoredDeclaration;
        auto value = receiver.emplace<EnumValueSymbol>("", SourceLocation{});
        REQUIRE(EnumValueSnapshotAccess::restore(receiver, *value, saved));
        declaration.values.push_back(value);
    }
    auto shared = receiver.emplace<DeclaredType>(*declaration.values[0],
                                                 DeclaredTypeFlags::EnumValues);
    sharedType.parent = declaration.values[0];
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*shared, sharedType));
    for (size_t i = 0; i < embeddedTypes.size(); i++) {
        auto& saved = embeddedTypes[i];
        auto value = const_cast<EnumValueSymbol*>(declaration.values[i]);
        saved.parent = value;
        saved.link = shared;
        REQUIRE(DeclaredTypeSnapshotAccess::restore(*value->getDeclaredType(), saved));
        auto captured = EnumValueSnapshotAccess::capture(receiver, *value);
        REQUIRE(captured);
        CHECK(captured->value == nullptr);
    }
    REQUIRE(EnumDeclarationSnapshotAccess::restore(receiver, **restoredDeclaration, declaration));
    auto captured = EnumDeclarationSnapshotAccess::capture(receiver, **restoredDeclaration);
    REQUIRE(captured);
    CHECK(captured->values == declaration.values);
    CHECK_FALSE(
        EnumDeclarationSnapshotAccess::restore(receiver, **restoredDeclaration, declaration));
    CHECK_FALSE(receiver.isFinalized());
}

TEST_CASE("Enum snapshots validate receiving ownership and retain cached invalid values",
          "[slcu]") {
    using namespace slang::serialization::detail;
    Compilation receiver;
    Compilation foreign;
    auto tree = SyntaxTree::fromText("enum { A } e;");
    foreign.addSyntaxTree(tree);
    auto unit = foreign.getCompilationUnits()[0];
    auto value = unit->getFirstMember();
    REQUIRE(value);
    REQUIRE(value->kind == SymbolKind::TransparentMember);
    value = &value->as<TransparentMemberSymbol>().wrapped;
    REQUIRE(value->kind == SymbolKind::EnumValue);
    auto declaration = value->as<EnumValueSymbol>().declaration;
    REQUIRE(declaration);
    CHECK_FALSE(EnumDeclarationSnapshotAccess::capture(receiver, *declaration));
    CHECK_FALSE(EnumDeclarationSnapshotAccess::allocate(receiver, declaration->syntax, *unit));
    auto saved = EnumValueSnapshotAccess::capture(foreign, value->as<EnumValueSymbol>());
    REQUIRE(saved);
    auto target = receiver.emplace<EnumValueSymbol>("", SourceLocation{});
    CHECK_FALSE(EnumValueSnapshotAccess::restore(receiver, *target, *saved));
    CHECK(target->name.empty());
    saved->declaration = nullptr;
    saved->value = receiver.allocConstant(ConstantValue{});
    REQUIRE(EnumValueSnapshotAccess::restore(receiver, *target, *saved));
    auto restored = EnumValueSnapshotAccess::capture(receiver, *target);
    REQUIRE(restored);
    REQUIRE(restored->value);
    CHECK_FALSE(*restored->value);
    CHECK_FALSE(EnumValueSnapshotAccess::restore(receiver, *target, *saved));
}
