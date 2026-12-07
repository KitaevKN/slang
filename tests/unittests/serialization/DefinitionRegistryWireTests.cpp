// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DefinitionRegistryCodec.h"
#include "../../../source/serialization/RecordWriter.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Definition registry wire validates ownership and scoped indexes", "[slcu]") {
    DefinitionRegistryPayload value;
    value.ownedDefinitions = {ObjectId{9}, ObjectId{2}};
    value.names = {{StringId{1}, {}, false, {ObjectId{9}}},
                   {StringId{2}, {}, true, {}},
                   {StringId{2}, localReference(ObjectId{5}), true, {ObjectId{2}}}};
    value.syntax = {{SyntaxId{8}, {}, ObjectId{9}},
                    {SyntaxId{7}, localReference(ObjectId{5}), ObjectId{2}}};
    auto encoded = encodeDefinitionRegistryPayload(value);
    REQUIRE(encoded);
    CHECK(validateDefinitionRegistryPayload(*encoded));
    auto decoded = decodeDefinitionRegistryPayload(*encoded);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    // Two owned definitions, three name entries, two name targets, two syntax entries.
    CHECK_FALSE(decodeDefinitionRegistryPayload(*encoded, {}, 8));
    CHECK(decodeDefinitionRegistryPayload(*encoded, {}, 9));
    CHECK_FALSE(decodeDefinitionRegistryPayload(*encoded, {}, 9, encoded->size() - 1));
    for (size_t size = 0; size < encoded->size(); size++)
        CHECK_FALSE(validateDefinitionRegistryPayload(std::span(*encoded).first(size)));
    auto badBytes = *encoded;
    badBytes.push_back(byte{0});
    CHECK_FALSE(validateDefinitionRegistryPayload(badBytes));
    auto bad = value;
    bad.ownedDefinitions.push_back(ObjectId{9});
    CHECK_FALSE(encodeDefinitionRegistryPayload(bad));
    bad = value;
    bad.syntax[0].definition = ObjectId{100};
    CHECK_FALSE(encodeDefinitionRegistryPayload(bad));
    bad = value;
    bad.syntax.push_back(bad.syntax.front());
    CHECK_FALSE(encodeDefinitionRegistryPayload(bad));
    bad = value;
    bad.names.push_back(bad.names.front());
    CHECK_FALSE(encodeDefinitionRegistryPayload(bad));
    bad = value;
    bad.names[0].definitions.push_back(ObjectId{9});
    CHECK_FALSE(encodeDefinitionRegistryPayload(bad));
    bad = value;
    bad.names[1].hasNestedDefinition = false;
    CHECK_FALSE(encodeDefinitionRegistryPayload(bad));
    bad = value;
    bad.names[2].hasNestedDefinition = false;
    CHECK_FALSE(encodeDefinitionRegistryPayload(bad));
    std::array input{RecordInput{RecordKind::DefinitionRegistry, 0, *encoded}};
    auto image = writeRecordTables(input, {});
    REQUIRE(image);
    CHECK(RecordTableView::read(*image));
    std::array duplicate{input[0], input[0]};
    CHECK_FALSE(writeRecordTables(duplicate, {}));
}

TEST_CASE("Definition registry bytes resolve to receiving ownership and lookup identities",
          "[slcu]") {
    Compilation destination;
    std::shared_ptr<SyntaxTree> tree;
    CompilationUnitSymbol* unit = nullptr;
    std::vector<std::unique_ptr<DefinitionSymbol>> storage;
    std::vector<const SyntaxNode*> syntax;
    std::vector<std::string> strings;
    std::vector<byte> bytes;
    {
        Compilation producer;
        tree = SyntaxTree::fromText("module m; endmodule\nmodule n; endmodule");
        producer.addSyntaxTree(tree);
        auto native = DefinitionRegistrySnapshotAccess::capture(producer);
        REQUIRE(native);
        REQUIRE(native->ownedDefinitions.size() == 2);
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            for (size_t i = 0; i < native->ownedDefinitions.size(); i++)
                if (native->ownedDefinitions[i] == &value)
                    return localReference(ObjectId{900 - i});
            return nonstd::make_unexpected("unexpected registry symbol"s);
        };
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
        DefinitionRegistryCaptureContext context{{symbol, string, {}}, node};
        auto captured = captureDefinitionRegistry(producer, context);
        REQUIRE(captured);
        auto encoded = encodeDefinitionRegistryPayload(*captured);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
        CHECK_FALSE(captureDefinitionRegistry(producer, context, 0));
        CHECK_FALSE(captureDefinitionRegistry(producer, context, 100, 0));
        auto localUnit = CompilationUnitSnapshotAccess::restore(destination,
                                                                destination.getDefaultLibrary(),
                                                                {});
        REQUIRE(localUnit);
        unit = *localUnit;
        for (auto definition : native->ownedDefinitions) {
            auto state = DefinitionSnapshotAccess::capture(*definition);
            REQUIRE(state);
            state->parent = unit;
            state->defaultNetType = &destination.getWireNetType();
            state->sourceLibrary = &destination.getDefaultLibrary();
            auto local = DefinitionSnapshotAccess::restore(destination, *state);
            REQUIRE(local);
            storage.push_back(std::move(*local));
        }
    }
    auto payload = decodeDefinitionRegistryPayload(bytes);
    REQUIRE(payload);
    bytes.clear();
    auto local = [&](ObjectId id) -> Symbol* {
        if (id.value == 999)
            return unit;
        return id.value <= 900 && 900 - id.value < storage.size()
                   ? storage[size_t(900 - id.value)].get()
                   : nullptr;
    };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref.tag == ReferenceTag::Local ? local(ObjectId{ref.value}) : nullptr;
    };
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (!id.value || id.value > strings.size())
            return nonstd::make_unexpected("missing string"s);
        return strings[size_t(id.value - 1)];
    };
    auto node = [&](SyntaxId id) -> const SyntaxNode* {
        return id.value && id.value <= syntax.size() ? syntax[size_t(id.value - 1)] : nullptr;
    };
    DefinitionRegistryRestoreContext context{{symbol, string, {}}, local, node};
    CHECK_FALSE(decodeDefinitionRegistrySnapshot(destination, *payload, context, 0));
    CHECK_FALSE(decodeDefinitionRegistrySnapshot(destination, *payload, context, 100, 0));
    auto invalid = *payload;
    invalid.names[0].scope = localReference(ObjectId{999});
    invalid.names[0].hasNestedDefinition = true;
    CHECK_FALSE(decodeDefinitionRegistrySnapshot(destination, invalid, context));
    invalid = *payload;
    invalid.syntax[0].syntax = SyntaxId{UINT64_MAX};
    CHECK_FALSE(decodeDefinitionRegistrySnapshot(destination, invalid, context));
    CHECK(destination.getDefinitions().empty());
    auto decoded = decodeDefinitionRegistrySnapshot(destination, *payload, context);
    REQUIRE(decoded);
    CHECK(destination.getDefinitions().empty());
    auto first = storage[0].get();
    auto second = storage[1].get();
    CHECK(decoded->ownedDefinitions == std::vector<const DefinitionSymbol*>{first, second});
    CompilationRegistrationSnapshot registration;
    registration.units = {unit};
    registration.root.members = {{unit, 1}};
    registration.trees = {tree};
    registration.libraries = {&destination.getDefaultLibrary()};
    REQUIRE(CompilationRegistrationSnapshotAccess::restore(destination, registration));
    REQUIRE(DefinitionRegistrySnapshotAccess::restore(destination, *decoded, storage));
    CHECK(storage.empty());
    CHECK(destination.getDefinition(*unit, first->getSyntax()->as<ModuleDeclarationSyntax>()) ==
          first);
    CHECK(destination.getDefinition(*unit, second->getSyntax()->as<ModuleDeclarationSyntax>()) ==
          second);
}
