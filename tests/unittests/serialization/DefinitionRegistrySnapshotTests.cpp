// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DefinitionRegistrySnapshot.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Definition registry restores exact duplicate order and syntax indexes", "[slcu]") {
    auto tree = SyntaxTree::fromText("module m; endmodule module m; endmodule module n; endmodule");
    Compilation destination;
    auto unit = destination.emplace<CompilationUnitSymbol>(destination,
                                                           destination.getDefaultLibrary());
    std::vector<const DefinitionSymbol*> expected;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto registry = DefinitionRegistrySnapshotAccess::capture(producer);
        REQUIRE(registry);
        REQUIRE(registry->ownedDefinitions.size() == 3);
        std::vector<std::unique_ptr<DefinitionSymbol>> storage;
        flat_hash_map<const DefinitionSymbol*, DefinitionSymbol*> remap;
        for (auto original : registry->ownedDefinitions) {
            auto snapshot = DefinitionSnapshotAccess::capture(*original);
            REQUIRE(snapshot);
            snapshot->parent = unit;
            snapshot->defaultNetType = &destination.getWireNetType();
            snapshot->sourceLibrary = &destination.getDefaultLibrary();
            auto restored = DefinitionSnapshotAccess::restore(destination, *snapshot);
            REQUIRE(restored);
            remap.emplace(original, restored->get());
            expected.push_back(restored->get());
            storage.push_back(std::move(*restored));
        }
        for (auto& definition : registry->ownedDefinitions)
            definition = remap.at(definition);
        for (auto& entry : registry->names) {
            CHECK(entry.scope == nullptr);
            for (auto& definition : entry.definitions)
                definition = remap.at(&definition->as<DefinitionSymbol>());
        }
        for (auto& entry : registry->syntax)
            entry.definition = remap.at(entry.definition);

        // A bad reference must not transfer ownership or partially publish indexes.
        auto invalid = *registry;
        invalid.names[0].definitions[0] = nullptr;
        CHECK_FALSE(DefinitionRegistrySnapshotAccess::restore(destination, invalid, storage));
        CHECK(destination.getDefinitions().empty());
        REQUIRE(storage.size() == 3);
        CHECK(storage[0].get() == expected[0]);
        invalid = *registry;
        invalid.names.push_back(invalid.names[0]);
        CHECK_FALSE(DefinitionRegistrySnapshotAccess::restore(destination, invalid, storage));
        invalid = *registry;
        invalid.syntax[0].definition = nullptr;
        CHECK_FALSE(DefinitionRegistrySnapshotAccess::restore(destination, invalid, storage));
        invalid = *registry;
        invalid.syntax.push_back(invalid.syntax[0]);
        CHECK_FALSE(DefinitionRegistrySnapshotAccess::restore(destination, invalid, storage));
        invalid = *registry;
        invalid.ownedDefinitions[0] = invalid.ownedDefinitions[1];
        CHECK_FALSE(DefinitionRegistrySnapshotAccess::restore(destination, invalid, storage));
        CHECK(destination.getDefinitions().empty());
        REQUIRE(storage.size() == 3);
        REQUIRE(DefinitionRegistrySnapshotAccess::restore(destination, *registry, storage));
        CHECK(storage.empty());
    }
    auto again = DefinitionRegistrySnapshotAccess::capture(destination);
    REQUIRE(again);
    CHECK(again->ownedDefinitions == expected);
    REQUIRE(again->names.size() == 2);
    for (auto& entry : again->names) {
        CHECK(entry.scope == nullptr);
        CHECK_FALSE(entry.hasNestedDefinition);
        if (entry.name == "m") {
            REQUIRE(entry.definitions.size() == 2);
            // Equal-priority insertion uses lower_bound, placing the newer declaration first.
            CHECK(entry.definitions[0] == expected[1]);
            CHECK(entry.definitions[1] == expected[0]);
        }
        else {
            CHECK(entry.name == "n");
            REQUIRE(entry.definitions.size() == 1);
            CHECK(entry.definitions[0] == expected[2]);
        }
    }
    REQUIRE(again->syntax.size() == 3);
    for (auto& entry : again->syntax) {
        REQUIRE(entry.definition->getParentScope() == unit);
        // The root key is retained exactly; this adapter does not publish unit root linkage.
        CHECK(entry.syntax == entry.definition->getSyntax());
    }
    std::vector<std::unique_ptr<DefinitionSymbol>> empty;
    CHECK_FALSE(DefinitionRegistrySnapshotAccess::restore(destination, *again, empty));
}

TEST_CASE("Definition registry capture rejects finalized compilations", "[slcu]") {
    Compilation compilation;
    REQUIRE(DefinitionRegistrySnapshotAccess::capture(compilation));
    compilation.getRoot();
    CHECK_FALSE(DefinitionRegistrySnapshotAccess::capture(compilation));
}
