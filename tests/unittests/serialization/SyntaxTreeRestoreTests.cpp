// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/RecordValueTable.h"
#include "../../../source/serialization/SyntaxTreeCapture.h"
#include "../../../source/serialization/SyntaxTreeRestore.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Common tree restoration owns shared wire referents", "[slcu]") {
    SourceManager manager;
    Compilation destination;
    std::shared_ptr<SyntaxTree> first;
    std::shared_ptr<SyntaxTree> second;
    std::weak_ptr<BumpAllocator> arena;
    const SourceLibrary* library = nullptr;
    const ConstantValue* retainedValue = nullptr;
    {
        SyntaxId rootId;
        SyntaxId extraId;
        LocationId locationId;
        LocationId noLocationId;
        LibraryId libraryId;
        SourceId sourceId;
        StringId stringId;
        ValueId valueId;
        auto bytes = [&]() {
            SourceManager source;
            SourceLibrary library("cells", 7);
            library.includeDirs = {"vendor/include"};
            auto a = SyntaxTree::fromText("`define N 2\nmodule a; localparam P = `N; endmodule",
                                          source, "same.sv", "", {}, &library);
            auto b = SyntaxTree::fromText("module b; a inst(); endmodule", source, "same.sv", "",
                                          {}, &library);
            auto extra = SyntaxTree::fromText("int hidden = 3;", source, "hidden.sv");
            std::array input{SyntaxTreeCaptureInput{ObjectId{100}, a.get()},
                             SyntaxTreeCaptureInput{ObjectId{UINT64_MAX}, b.get()}};
            std::array<const SyntaxNode*, 1> nodes{&extra->root()};
            auto loc = a->root().getFirstToken().location();
            std::array locations{loc, SourceLocation::NoLocation};
            auto captured = captureSyntaxTrees(source, input, nodes, locations);
            REQUIRE(captured);
            rootId = captured->syntaxIds.at(&a->root());
            extraId = captured->syntaxIds.at(&extra->root());
            locationId = captured->locationIds.at(loc);
            noLocationId = captured->locationIds.at(SourceLocation::NoLocation);
            sourceId = SourceId{captured->sourceIds.at(loc.buffer())};
            libraryId = captured->libraryIds.at(&library);
            auto strings = RecordStringTable::create(captured->records, 10000, 1000000);
            REQUIRE(strings);
            auto text = strings->intern("semantic-only text", captured->records);
            REQUIRE(text);
            stringId = *text;
            auto values = RecordValueTable::create(captured->records);
            REQUIRE(values);
            auto value = values->intern(ConstantValue(SVInt(32, 7, false)), *strings,
                                        captured->records);
            REQUIRE(value);
            valueId = *value;
            std::vector<RecordInput> records;
            for (auto& record : captured->records)
                records.push_back({record.kind, record.id, record.payload});
            auto image = writeRecordTables(records, {});
            REQUIRE(image);
            return std::move(*image);
        }();
        auto view = RecordTableView::read(bytes);
        REQUIRE(view);
        auto restored = RestoredSyntaxTrees::restore(destination, manager, *view);
        REQUIRE(restored);
        first = restored->getTree(ObjectId{100});
        second = restored->getTree(ObjectId{UINT64_MAX});
        REQUIRE(first);
        REQUIRE(second);
        arena = restored->getArena();
        CHECK(restored->getSyntax(rootId) == &first->root());
        auto extra = restored->getSyntax(extraId);
        REQUIRE(extra);
        CHECK(extra->toString().find("hidden") != std::string::npos);
        CHECK(first->getMacroRefs().size() == 1);
        CHECK(second->getMacroRefs().empty());
        auto text = restored->getString(stringId);
        REQUIRE(text);
        CHECK(*text == "semantic-only text");
        auto value = restored->getValue(valueId);
        REQUIRE(value);
        retainedValue = value;
        CHECK(value->integer() == SVInt(32, 7, false));
        auto location = restored->getLocation(locationId);
        REQUIRE(location);
        CHECK(*location == first->root().getFirstToken().location());
        auto none = restored->getLocation(noLocationId);
        REQUIRE(none);
        CHECK(*none == SourceLocation::NoLocation);
        library = restored->getLibrary(libraryId);
        REQUIRE(library);
        CHECK(first->getSourceLibrary() == library);
        CHECK(second->getSourceLibrary() == library);
        auto source = restored->getSource(sourceId);
        REQUIRE(source);
        CHECK(source->id == location->buffer());
        CHECK(source->library == library);
        CHECK_FALSE(restored->getTree({}));
        CHECK_FALSE(restored->getSyntax({}));
        CHECK_FALSE(restored->getToken({}));
        CHECK_FALSE(restored->getSource({}));
        CHECK_FALSE(restored->getLibrary({}));
        CHECK_FALSE(restored->getValue({}));
        CHECK_FALSE(restored->getString({}));
        CHECK_FALSE(restored->getLocation(LocationId{UINT64_MAX}));
        auto empty = restored->getLocation({});
        REQUIRE(empty);
        CHECK(*empty == SourceLocation{});
        SyntaxGraphLimits limits;
        limits.maxObjects = 0;
        CHECK_FALSE(RestoredSyntaxTrees::restore(destination, manager, *view, limits));
        SourceLibrary conflicting("cells", 99);
        conflicting.isDefault = true;
        Compilation conflict({}, &conflicting);
        CHECK_FALSE(RestoredSyntaxTrees::restore(conflict, manager, *view));
    }
    CHECK_FALSE(arena.expired());
    REQUIRE(retainedValue);
    CHECK(retainedValue->integer() == SVInt(32, 7, false));
    CHECK(first->root().toString().find("module a") != std::string::npos);
    CHECK(second->root().toString().find("module b") != std::string::npos);
    CHECK(library->name == "cells");
    CHECK(library->priority == 7);
    REQUIRE(library->includeDirs.size() == 1);
    CHECK(library->includeDirs[0] == "vendor/include");
    first.reset();
    CHECK_FALSE(arena.expired());
    CHECK(second->root().toString().find("module b") != std::string::npos);
    second.reset();
    CHECK(arena.expired());
    CHECK(library->name == "cells");
}
