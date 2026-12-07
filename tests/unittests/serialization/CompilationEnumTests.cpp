// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/EnumSnapshot.h"
#include "../../../source/serialization/RecordWriter.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation enum registry records require sorted unique local identities", "[slcu]") {
    CompilationEnumPayload value{{ObjectId{1}, ObjectId{UINT64_MAX}}};
    auto bytes = encodeCompilationEnums(value);
    REQUIRE(bytes);
    CHECK(bytes->size() == 24);
    CHECK(validateCompilationEnumPayload(*bytes));
    auto decoded = decodeCompilationEnums(*bytes, 2);
    REQUIRE(decoded);
    CHECK(decoded->declarations == value.declarations);
    CHECK_FALSE(decodeCompilationEnums(*bytes, 1));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateCompilationEnumPayload(std::span(*bytes).first(size)));
    auto invalid = *bytes;
    invalid.push_back(byte{0});
    CHECK_FALSE(validateCompilationEnumPayload(invalid));
    invalid = *bytes;
    std::copy(invalid.begin() + 8, invalid.begin() + 16, invalid.begin() + 16);
    CHECK_FALSE(validateCompilationEnumPayload(invalid));
    value.declarations[1] = ObjectId{1};
    CHECK_FALSE(encodeCompilationEnums(value));
    value.declarations = {ObjectId{2}, ObjectId{1}};
    CHECK_FALSE(encodeCompilationEnums(value));
    value.declarations = {ObjectId{0}};
    CHECK_FALSE(encodeCompilationEnums(value));
    value.declarations.clear();
    auto empty = encodeCompilationEnums(value);
    REQUIRE(empty);
    CHECK(empty->size() == 8);
    CHECK(decodeCompilationEnums(*empty, 0));
    RecordInput input{RecordKind::CompilationEnumState, 0, *bytes};
    auto image = writeRecordTables(std::span(&input, 1), {});
    REQUIRE(image);
    CHECK(RecordTableView::read(*image));
    RecordInput duplicated[] = {input, input};
    CHECK_FALSE(writeRecordTables(duplicated, {}));
}

TEST_CASE("Compilation enum index publishes native descriptors without rebuilding values",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("enum { A } a; package p; enum { B } b; endpackage");
    Compilation producer;
    producer.addSyntaxTree(tree);
    auto saved = CompilationRegistrationSnapshotAccess::captureEnums(producer);
    REQUIRE(saved);
    REQUIRE(saved->declarations.size() == 2);
    CHECK(saved->declarations[0]->values[0]->name == "A");
    CHECK(saved->declarations[1]->values[0]->name == "B");
    auto repeated = CompilationRegistrationSnapshotAccess::captureEnums(producer);
    REQUIRE(repeated);
    CHECK(repeated->declarations == saved->declarations);
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::captureEnums(producer, 1));
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::captureEnums(producer, 2, 0));
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::captureEnums(producer, 2, 100, 0));
    CHECK_FALSE(producer.isFinalized());

    Compilation receiver;
    auto unit = CompilationUnitSnapshotAccess::allocate(receiver, receiver.getDefaultLibrary());
    REQUIRE(unit);
    CompilationEnumSnapshot restored;
    for (auto original : saved->declarations) {
        auto declaration = EnumDeclarationSnapshotAccess::allocate(receiver, original->syntax,
                                                                   **unit);
        REQUIRE(declaration);
        auto value = receiver.emplace<EnumValueSymbol>("saved", SourceLocation{});
        value->declaration = *declaration;
        const EnumValueSymbol* values[] = {value};
        (*declaration)->values = receiver.copyFrom(std::span<const EnumValueSymbol* const>(values));
        restored.declarations.push_back(*declaration);
    }
    REQUIRE(CompilationRegistrationSnapshotAccess::restoreEnums(receiver, restored));
    for (auto declaration : restored.declarations) {
        CHECK(receiver.getEnumDeclaration(declaration->syntax, **unit) == declaration);
        CHECK(declaration->values[0]->name == "saved");
        auto value = EnumValueSnapshotAccess::capture(receiver, *declaration->values[0]);
        REQUIRE(value);
        CHECK(value->value == nullptr);
    }
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreEnums(receiver, restored));
    CHECK_FALSE(receiver.isFinalized());

    Compilation empty;
    auto scope = CompilationUnitSnapshotAccess::allocate(empty, empty.getDefaultLibrary());
    REQUIRE(scope);
    auto a = EnumDeclarationSnapshotAccess::allocate(empty, saved->declarations[0]->syntax,
                                                     **scope);
    auto b = EnumDeclarationSnapshotAccess::allocate(empty, saved->declarations[0]->syntax,
                                                     **scope);
    REQUIRE(a);
    REQUIRE(b);
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreEnums(empty, {{*a, *b}}));
    CHECK(empty.getEnumDeclaration((*a)->syntax, **scope) == nullptr);
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreEnums(empty, {{nullptr}}));
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreEnums(empty, *saved));
    CHECK(empty.getEnumDeclaration((*a)->syntax, **scope) == nullptr);
    empty.freeze();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreEnums(empty, {{*a}}));
    empty.unfreeze();
    REQUIRE(CompilationRegistrationSnapshotAccess::restoreEnums(empty, {{*a}}));
    CHECK((*a)->values.empty());
    CHECK(empty.getEnumDeclaration((*a)->syntax, **scope) == *a);
}

TEST_CASE("Enum registry includes declarations whose value expansion produced no symbols",
          "[slcu]") {
    Compilation compilation;
    compilation.addSyntaxTree(SyntaxTree::fromText("enum { A[0] } e;"));
    auto snapshot = CompilationRegistrationSnapshotAccess::captureEnums(compilation);
    REQUIRE(snapshot);
    REQUIRE(snapshot->declarations.size() == 1);
    CHECK(snapshot->declarations.front()->values.empty());
    CHECK_FALSE(compilation.isFinalized());
}
