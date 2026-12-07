// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinSymbols.h"
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/PackageSnapshot.h"
#include "../../../source/serialization/RegistrationCodec.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Registration codec prepares receiving bindings before root publication", "[slcu]") {
    SourceManager source;
    Compilation destination;
    auto builtins = BuiltinSymbols::create(destination);
    REQUIRE(builtins);
    std::shared_ptr<SyntaxTree> tree;
    CompilationUnitSymbol* unit = nullptr;
    PackageSymbol* package = nullptr;
    ObjectId unitId, treeId, packageId;
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> syntax;
    std::vector<byte> bytes;
    {
        Compilation producer;
        tree = SyntaxTree::fromText(R"(
package p; endpackage
`timescale 1ns/1ps
module m; missing a(); other b(); endmodule
)",
                                    source);
        producer.addSyntaxTree(tree);
        auto native = CompilationRegistrationSnapshotAccess::capture(producer);
        REQUIRE(native);
        REQUIRE(native->units.size() == 1);
        REQUIRE(native->packages.size() == 1);
        auto nativeBuiltins = BuiltinSymbols::create(producer);
        REQUIRE(nativeBuiltins);
        ObjectTable objects(1000, nativeBuiltins->getCodes());
        REQUIRE(nativeBuiltins->bind(objects));
        auto symbol = [&](const Symbol& value) { return objects.reference(&value); };
        auto string = [&](std::string_view value) -> nonstd::expected<StringId, std::string> {
            auto it = std::ranges::find(strings, value);
            if (it != strings.end())
                return StringId{uint64_t(it - strings.begin()) + 1};
            strings.emplace_back(value);
            return StringId{strings.size()};
        };
        auto node = [&](const SyntaxNode& value) -> nonstd::expected<SyntaxId, std::string> {
            auto it = std::ranges::find(syntax, &value);
            if (it != syntax.end())
                return SyntaxId{uint64_t(it - syntax.begin()) + 1};
            syntax.push_back(&value);
            return SyntaxId{syntax.size()};
        };
        auto treeRef = [&](const SyntaxTree& value) { return objects.reference(&value); };
        auto library = [&](const SourceLibrary& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == &producer.getDefaultLibrary());
            return localReference(LibraryId{1});
        };
        RegistrationCaptureContext context{
            {symbol, string, nativeBuiltins->getCodes()}, node, treeRef, library};
        auto captured = captureRegistration(producer, context);
        REQUIRE(captured);
        REQUIRE(captured->units.size() == 1);
        REQUIRE(captured->packages.size() == 1);
        REQUIRE(captured->trees.size() == 1);
        REQUIRE(native->metadata.size() == 2);
        CHECK(captured->metadata.size() == native->metadata.size());
        unitId = captured->units[0];
        treeId = captured->trees[0];
        packageId = captured->packages[0];
        auto encoded = encodeRegistrationPayload(*captured, nativeBuiltins->getCodes());
        REQUIRE(encoded);
        bytes = std::move(*encoded);
        CHECK_FALSE(captureRegistration(producer, context, 0));
        CHECK_FALSE(captureRegistration(producer, context, 1000, 0));
        auto unitState = CompilationUnitSnapshotAccess::capture(*native->units[0]);
        auto localUnit = CompilationUnitSnapshotAccess::restore(destination,
                                                                destination.getDefaultLibrary(),
                                                                unitState);
        REQUIRE(localUnit);
        unit = *localUnit;
        auto packageState = PackageSnapshotAccess::capture(producer, *native->packages[0]);
        REQUIRE(packageState);
        packageState->defaultNetType = &destination.getWireNetType();
        auto localPackage = PackageSnapshotAccess::restore(destination, *packageState);
        REQUIRE(localPackage);
        package = *localPackage;
    }
    auto payload = decodeRegistrationPayload(bytes, builtins->getCodes());
    REQUIRE(payload);
    bytes.clear();
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref.tag == ReferenceTag::Builtin)
            return builtins->resolve(ref);
        if (ref == localReference(unitId))
            return unit;
        if (ref == localReference(packageId))
            return package;
        return nullptr;
    };
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (!id.value || id.value > strings.size())
            return nonstd::make_unexpected("missing string"s);
        return strings[size_t(id.value - 1)];
    };
    auto node = [&](SyntaxId id) -> const SyntaxNode* {
        return id.value && id.value <= syntax.size() ? syntax[size_t(id.value - 1)] : nullptr;
    };
    auto treeRef = [&](ObjectId id) { return id == treeId ? tree : nullptr; };
    auto library = [&](LibraryId id) -> const SourceLibrary* {
        return id == LibraryId{1} ? &destination.getDefaultLibrary() : nullptr;
    };
    RegistrationRestoreContext context{
        {symbol, string, builtins->getCodes()}, node, treeRef, library};
    CHECK_FALSE(decodeRegistrationSnapshot(destination, *payload, context, 0));
    CHECK_FALSE(decodeRegistrationSnapshot(destination, *payload, context, 1000, 0));
    auto invalid = *payload;
    invalid.packages[0] = unitId;
    CHECK_FALSE(decodeRegistrationSnapshot(destination, invalid, context));
    invalid = *payload;
    invalid.metadata[0].syntax = SyntaxId{UINT64_MAX};
    CHECK_FALSE(decodeRegistrationSnapshot(destination, invalid, context));
    invalid = *payload;
    invalid.metadata[0].defaultNetType = localReference(packageId);
    CHECK_FALSE(decodeRegistrationSnapshot(destination, invalid, context));
    invalid = *payload;
    std::reverse(invalid.globalInstantiations.begin(), invalid.globalInstantiations.end());
    CHECK_FALSE(decodeRegistrationSnapshot(destination, invalid, context));
    CHECK(unit->getParentScope() == nullptr);
    CHECK(destination.getPackage("p") == nullptr);
    CHECK(destination.getSyntaxTrees().empty());
    auto decoded = decodeRegistrationSnapshot(destination, *payload, context);
    REQUIRE(decoded);
    CHECK(unit->getParentScope() == nullptr);
    CHECK(decoded->metadata[0].defaultNetType == &destination.getWireNetType());
    CHECK(decoded->metadata[0].tree == tree.get());
    CHECK(decoded->anyElemsWithTimescales);
    CHECK(decoded->globalInstantiations == std::vector<std::string>{"missing", "other"});
    REQUIRE(CompilationRegistrationSnapshotAccess::restore(destination, *decoded));
    CHECK(unit->getParentScope() != nullptr);
    CHECK(destination.getPackage("p") == package);
    CHECK(destination.getSyntaxTrees()[0] == tree);
}
