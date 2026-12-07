// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/DeclaredTypeRecords.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/EnumGraph.h"
#include "../../../source/serialization/EnumSnapshot.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/RestoredSymbolTable.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticRestore.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

namespace {
struct EnumGraphFixture {
    BuiltinReference root{RecordDomain::Object, 1};
    EnumDeclarationPayload declaration;
    EnumValuePayload values[2];
    DeclaredTypePayload shared;
    DeclaredTypePayload embedded[2];

    EnumGraphFixture() {
        declaration.syntax = SyntaxId{1};
        declaration.scope = {ReferenceTag::Builtin, RecordDomain::Object, 1};
        declaration.sharedType = ObjectId{10};
        declaration.values = {ObjectId{1}, ObjectId{2}};
        shared.parent = localReference(ObjectId{1});
        shared.typeSyntax = declaration.syntax;
        shared.flags = uint32_t(1) << 18;
        for (size_t i = 0; i < 2; i++) {
            values[i].common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::EnumValue);
            values[i].common.name = StringId{i + 1};
            values[i].declaration = localReference(ObjectId{100});
            values[i].declaredType = ObjectId{11 + i};
            embedded[i].parent = localReference(ObjectId{i + 1});
            embedded[i].hasLink = true;
            embedded[i].link = localReference(ObjectId{10});
        }
    }

    std::vector<byte> image(bool duplicateDeclaration = false) const {
        std::vector<std::vector<byte>> storage;
        std::vector<RecordInput> records;
        auto add = [&](RecordKind kind, uint64_t id, auto encoded) {
            REQUIRE(encoded);
            storage.push_back(std::move(*encoded));
            records.push_back({kind, id, storage.back()});
        };
        auto builtins = std::span(&root, 1);
        add(RecordKind::EnumDeclaration, 100, encodeEnumDeclarationPayload(declaration, builtins));
        if (duplicateDeclaration)
            add(RecordKind::EnumDeclaration, 101,
                encodeEnumDeclarationPayload(declaration, builtins));
        add(RecordKind::DeclaredType, 10, encodeDeclaredTypePayload(shared));
        for (size_t i = 0; i < 2; i++) {
            add(RecordKind::EnumValue, i + 1, encodeEnumValuePayload(values[i]));
            add(RecordKind::DeclaredType, 11 + i, encodeDeclaredTypePayload(embedded[i]));
        }
        auto bytes = writeRecordTables(records, {});
        REQUIRE(bytes);
        return *bytes;
    }
};
} // namespace

TEST_CASE("Enum graph indexing validates both embedded and shared type ownership", "[slcu]") {
    EnumGraphFixture fixture;
    auto bytes = fixture.image();
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto builtins = std::span(&fixture.root, 1);
    auto indexed = indexEnumDeclarations(*view, builtins, 1, 2);
    REQUIRE(indexed);
    REQUIRE(indexed->size() == 1);
    CHECK(indexed->front().id == ObjectId{100});
    CHECK(indexed->front().payload.values == fixture.declaration.values);
    CHECK(indexed->front().payload.sharedType == ObjectId{10});
    CHECK_FALSE(indexEnumDeclarations(*view, {}, 1, 2));
    CHECK_FALSE(indexEnumDeclarations(*view, builtins, 0, 2));
    CHECK_FALSE(indexEnumDeclarations(*view, builtins, 1, 1));

    auto rejected = [&](const EnumGraphFixture& invalid, bool duplicate = false) {
        auto image = invalid.image(duplicate);
        auto table = RecordTableView::read(image);
        REQUIRE(table);
        CHECK_FALSE(indexEnumDeclarations(*table, builtins));
    };
    auto invalid = fixture;
    invalid.shared.flags = 0;
    rejected(invalid);
    invalid = fixture;
    invalid.shared.parent = localReference(ObjectId{2});
    rejected(invalid);
    invalid = fixture;
    invalid.shared.typeSyntax = SyntaxId{2};
    rejected(invalid);
    invalid = fixture;
    invalid.embedded[1].parent = localReference(ObjectId{1});
    rejected(invalid);
    invalid = fixture;
    invalid.embedded[1].link = localReference(ObjectId{11});
    rejected(invalid);
    invalid = fixture;
    invalid.values[1].declaredType = ObjectId{10};
    rejected(invalid);
    invalid = fixture;
    invalid.values[1].declaration = localReference(ObjectId{101});
    rejected(invalid);
    invalid = fixture;
    invalid.declaration.scope = localReference(ObjectId{1});
    rejected(invalid);
    invalid = fixture;
    invalid.declaration.values[1] = ObjectId{3};
    rejected(invalid);
    invalid = fixture;
    invalid.declaration.sharedType = ObjectId{99};
    rejected(invalid);
    rejected(fixture, true);

    // The omitted value still points at this local declaration; the reverse
    // ownership pass must reject it even though the retained value is coherent.
    invalid = fixture;
    invalid.declaration.values.pop_back();
    rejected(invalid);
}

TEST_CASE("Enum receiving table distinguishes embedded and standalone type identities", "[slcu]") {
    EnumGraphFixture fixture;
    auto bytes = fixture.image();
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    Compilation receiver;
    auto table = RestoredSymbolTable::create(receiver, *view, std::span(&fixture.root, 1));
    REQUIRE(table);
    CHECK(table->size() == 6);
    REQUIRE(table->getEnumDeclarations().size() == 1);
    auto a = receiver.emplace<EnumValueSymbol>("A", SourceLocation{});
    auto b = receiver.emplace<EnumValueSymbol>("B", SourceLocation{});
    REQUIRE(table->bind(ObjectId{1}, *a));
    REQUIRE(table->bind(ObjectId{2}, *b));
    REQUIRE(table->bind(ObjectId{11}, *a->getDeclaredType()));
    REQUIRE(table->bind(ObjectId{12}, *b->getDeclaredType()));
    CHECK(table->getDeclaredTypeId(ObjectId{1}) == ObjectId{11});
    CHECK(table->getDeclaredTypeId(ObjectId{2}) == ObjectId{12});
    CHECK_FALSE(table->bind(ObjectId{10}, *a->getDeclaredType()));
    auto wrong = receiver.emplace<DeclaredType>(*b, DeclaredTypeFlags::EnumValues);
    CHECK_FALSE(table->bind(ObjectId{10}, *wrong));
    auto shared = receiver.emplace<DeclaredType>(*a, DeclaredTypeFlags::EnumValues);
    REQUIRE(table->bind(ObjectId{10}, *shared));
    REQUIRE(table->bind(ObjectId{10}, *shared));
    CHECK(table->getDeclaredType(ObjectId{10}) == shared);
    auto duplicate = receiver.emplace<DeclaredType>(*a, DeclaredTypeFlags::EnumValues);
    CHECK_FALSE(table->bind(ObjectId{10}, *duplicate));
    CHECK_FALSE(table->bind(ObjectId{11}, *shared));
    CHECK_FALSE(table->bind(ObjectId{100}, *shared));
    CHECK_FALSE(table->allBound());

    auto tree = SyntaxTree::fromText("enum { A, B } e;");
    Compilation source;
    source.addSyntaxTree(tree);
    auto member = source.getCompilationUnits()[0]->getFirstMember();
    REQUIRE(member);
    REQUIRE(member->kind == SymbolKind::TransparentMember);
    auto declaration =
        member->as<TransparentMemberSymbol>().wrapped.as<EnumValueSymbol>().declaration;
    REQUIRE(declaration);
    auto restored = EnumDeclarationSnapshotAccess::allocate(receiver, declaration->syntax,
                                                            receiver.getRootNoFinalize());
    REQUIRE(restored);
    CHECK_FALSE(table->bind(ObjectId{10}, **restored));
    REQUIRE(table->bind(ObjectId{100}, **restored));
    REQUIRE(table->bind(ObjectId{100}, **restored));
    CHECK(table->getEnumDeclaration(ObjectId{100}) == *restored);
    CHECK(table->getEnumDeclaration(ObjectId{1}) == nullptr);
    CHECK(table->allBound());
    auto other = EnumDeclarationSnapshotAccess::allocate(receiver, declaration->syntax,
                                                         receiver.getRootNoFinalize());
    REQUIRE(other);
    CHECK_FALSE(table->bind(ObjectId{100}, **other));
}

TEST_CASE("Staged semantic restore allocates enum cycles before applying their fields", "[slcu]") {
    EnumGraphFixture fixture;
    auto bytes = fixture.image();
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto tree = SyntaxTree::fromText("enum { A, B } e;");
    Compilation source;
    source.addSyntaxTree(tree);
    auto member = source.getCompilationUnits()[0]->getFirstMember();
    REQUIRE(member);
    auto declaration =
        member->as<TransparentMemberSymbol>().wrapped.as<EnumValueSymbol>().declaration;
    REQUIRE(declaration);
    Compilation receiver;
    auto builtins = std::span(&fixture.root, 1);
    auto table = RestoredSymbolTable::create(receiver, *view, builtins);
    REQUIRE(table);
    auto string = [](StringId id) -> nonstd::expected<std::string_view, std::string> {
        return id.value == 1 ? "A"sv : "B"sv;
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        return id.value == 1 ? &declaration->syntax : nullptr;
    };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref == fixture.declaration.scope ? &receiver.getRootNoFinalize() : nullptr;
    };
    auto type = [](const Reference&) -> const DeclaredType* { return nullptr; };
    auto expression = [](const Reference&) -> const Expression* { return nullptr; };
    auto statement = [](const Reference&) -> const Statement* { return nullptr; };
    auto timing = [](const Reference&) -> const TimingControl* { return nullptr; };
    auto dimensions = [](const Reference&) -> const VariableDimensions* { return nullptr; };
    auto library = [](const Reference&) -> const SourceLibrary* { return nullptr; };
    auto value = [](ValueId) -> const ConstantValue* { return nullptr; };
    auto syntaxTree = [](const Reference&) -> const SyntaxTree* { return nullptr; };
    SemanticRestoreContext context{string,     location,   syntax,  symbol,     type,
                                   expression, statement,  timing,  dimensions, library,
                                   value,      syntaxTree, builtins};
    REQUIRE(allocateSemanticSymbols(receiver, *view, *table, context));
    REQUIRE(table->allBound());
    auto restoredDeclaration = table->getEnumDeclaration(ObjectId{100});
    REQUIRE(restoredDeclaration);
    CHECK(restoredDeclaration->values.empty());
    auto shared = table->getDeclaredType(ObjectId{10});
    REQUIRE(shared);
    CHECK(shared != table->getDeclaredType(ObjectId{11}));
    for (auto& record : view->getRecords()) {
        if (isSymbolRecordKind(RecordKind(record.kind)))
            REQUIRE(restoreSemanticSymbol(receiver, *view, *table, ObjectId{record.id}, context));
    }
    for (auto& record : view->getRecords()) {
        if (record.kind == uint32_t(RecordKind::DeclaredType))
            REQUIRE(restoreSemanticDeclaredType(*view, *table, ObjectId{record.id}, context));
    }
    REQUIRE(restoreSemanticEnums(receiver, *view, *table, context));
    REQUIRE(restoredDeclaration->values.size() == 2);
    CHECK(restoredDeclaration->values[0] == table->getSymbol(ObjectId{1}));
    CHECK(restoredDeclaration->values[1] == table->getSymbol(ObjectId{2}));
    CHECK(restoredDeclaration->values[0]->name == "A");
    CHECK(restoredDeclaration->values[1]->name == "B");
    for (auto enumValue : restoredDeclaration->values) {
        CHECK(enumValue->declaration == restoredDeclaration);
        CHECK(enumValue->getDeclaredType()->getLinkTarget() == shared);
        auto snapshot = EnumValueSnapshotAccess::capture(receiver, *enumValue);
        REQUIRE(snapshot);
        CHECK(snapshot->value == nullptr);
    }
    CHECK_FALSE(receiver.isFinalized());
    CHECK_FALSE(receiver.isElaborated());
    // Compiled-unit publication must separately install the enum registry.
    CHECK(receiver.getEnumDeclaration(declaration->syntax, receiver.getRootNoFinalize()) ==
          nullptr);
}

TEST_CASE("Registered capture discovers enum descriptors through native transparent members",
          "[slcu]") {
    SourceManager source;
    Compilation compilation;
    compilation.addSyntaxTree(SyntaxTree::fromText("enum { A, B = 3 } e;", source, "enum.sv"));
    auto symbols = BuiltinSymbols::create(compilation);
    REQUIRE(symbols);
    auto types = BuiltinDeclaredTypes::create(*symbols);
    REQUIRE(types);
    std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
    codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
    ObjectTable objects(1'000'000, codes);
    REQUIRE(symbols->bind(objects));
    REQUIRE(types->bind(objects));
    auto captured = captureRegisteredGraph(compilation, source, objects, codes);
    if (!captured)
        INFO(captured.error());
    REQUIRE(captured);
    auto count = [&](RecordKind kind) {
        return std::ranges::count_if(captured->records,
                                     [&](auto& record) { return record.kind == kind; });
    };
    CHECK(count(RecordKind::EnumDeclaration) == 1);
    CHECK(count(RecordKind::EnumValue) == 2);
    CHECK(count(RecordKind::TransparentMember) == 2);
    CHECK(count(RecordKind::DeclaredType) == 4);
    std::vector<RecordInput> records;
    for (auto& record : captured->records)
        records.push_back({record.kind, record.id, record.payload});
    auto bytes = writeRecordTables(records, {});
    REQUIRE(bytes);
    auto view = RecordTableView::read(*bytes);
    REQUIRE(view);
    auto indexed = indexEnumDeclarations(*view, codes);
    REQUIRE(indexed);
    REQUIRE(indexed->size() == 1);
    auto owners = indexDeclaredTypeOwners(*view, codes);
    REQUIRE(owners);
    CHECK(std::ranges::count_if(*owners,
                                [](auto& owner) { return owner.enumDeclaration.value != 0; }) == 1);
    CHECK_FALSE(compilation.isFinalized());
    CHECK_FALSE(compilation.isElaborated());
    auto member = compilation.getCompilationUnits()[0]->getFirstMember();
    REQUIRE(member);
    auto declaration =
        member->as<TransparentMemberSymbol>().wrapped.as<EnumValueSymbol>().declaration;
    REQUIRE(declaration);
    for (auto value : declaration->values) {
        auto snapshot = EnumValueSnapshotAccess::capture(compilation, *value);
        REQUIRE(snapshot);
        CHECK(snapshot->value == nullptr);
        auto type = DeclaredTypeSnapshotAccess::capture(*value->getDeclaredType());
        REQUIRE(type);
        CHECK(type->type == nullptr);
    }
}
