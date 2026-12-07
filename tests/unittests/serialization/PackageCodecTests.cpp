// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinSymbols.h"
#include "../../../source/serialization/PackageCodec.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Package wire codec restores export metadata with receiving builtin identities",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("package p; import std::*; export std::process; endpackage");
    REQUIRE(tree->diagnostics().empty());
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> nodes;
    std::vector<SourceLocation> locations;
    std::vector<std::vector<byte>> records;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto package = producer.getPackage("p");
        REQUIRE(package);
        auto builtins = BuiltinSymbols::create(producer);
        REQUIRE(builtins);
        auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(text);
            return StringId{strings.size()};
        };
        auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
            locations.push_back(value);
            return LocationId{locations.size()};
        };
        auto syntax = [&](const SyntaxNode& value) -> nonstd::expected<SyntaxId, std::string> {
            nodes.push_back(&value);
            return SyntaxId{nodes.size()};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            auto ref = builtins->find(value);
            REQUIRE(ref);
            return *ref;
        };
        for (bool resolved : {false, true}) {
            if (resolved)
                package->resolveExports();
            auto value = capturePackage(producer, *package, {string, location, syntax, symbol},
                                        builtins->getCodes());
            REQUIRE(value);
            REQUIRE(value->exports);
            CHECK(value->exports->resolved == resolved);
            auto bytes = encodePackagePayload(*value, builtins->getCodes());
            REQUIRE(bytes);
            for (size_t size = 0; size < bytes->size(); size++)
                CHECK_FALSE(validatePackagePayload(std::span(*bytes).first(size)));
            auto invalid = *bytes;
            invalid.push_back(byte{0});
            CHECK_FALSE(validatePackagePayload(invalid));
            CHECK_FALSE(decodePackagePayload(*bytes, builtins->getCodes(), 0));
            CHECK_FALSE(decodePackagePayload(*bytes));
            auto copy = *value;
            copy.defaultNetType = {};
            CHECK_FALSE(encodePackagePayload(copy, builtins->getCodes()));
            copy = *value;
            copy.lifetime = UINT32_MAX;
            CHECK_FALSE(encodePackagePayload(copy, builtins->getCodes()));
            copy = *value;
            copy.exports->declarations.clear();
            CHECK_FALSE(encodePackagePayload(copy, builtins->getCodes()));
            if (resolved) {
                copy = *value;
                copy.exports->resolved = false;
                CHECK_FALSE(encodePackagePayload(copy, builtins->getCodes()));
            }
            records.push_back(std::move(*bytes));
        }
    }
    Compilation destination;
    auto builtins = BuiltinSymbols::create(destination);
    REQUIRE(builtins);
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (!id.value || id.value > strings.size())
            return nonstd::make_unexpected("missing package name"s);
        return strings[size_t(id.value - 1)];
    };
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        if (!id.value || id.value > locations.size())
            return nonstd::make_unexpected("missing package location"s);
        return locations[size_t(id.value - 1)];
    };
    bool wrongSyntax = false;
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        if (wrongSyntax)
            return &tree->root();
        return id.value && id.value <= nodes.size() ? nodes[size_t(id.value - 1)] : nullptr;
    };
    auto symbol = [&](const Reference& ref) { return builtins->resolve(ref); };
    for (size_t i = 0; i < records.size(); i++) {
        auto value = decodePackagePayload(records[i], builtins->getCodes());
        REQUIRE(value);
        CHECK_FALSE(restorePackage(destination, *value, {string, location, syntax, symbol},
                                   builtins->getCodes(), 0));
        CHECK_FALSE(restorePackage(destination, *value, {string, location, syntax, symbol},
                                   builtins->getCodes(), 100, 0));
        wrongSyntax = true;
        CHECK_FALSE(restorePackage(destination, *value, {string, location, syntax, symbol},
                                   builtins->getCodes()));
        wrongSyntax = false;
        auto restored = restorePackage(destination, *value, {string, location, syntax, symbol},
                                       builtins->getCodes());
        REQUIRE(restored);
        CHECK((*restored)->name == "p");
        CHECK((*restored)->getFirstMember() == nullptr);
        auto snapshot = PackageSnapshotAccess::capture(destination, **restored);
        REQUIRE(snapshot);
        REQUIRE(snapshot->exports);
        REQUIRE(snapshot->exports->explicitSymbols);
        CHECK_FALSE(snapshot->exports->wildcardPackages);
        CHECK(snapshot->exports->resolved == (i == 1));
        if (i == 1) {
            auto process = destination.getStdPackage().getUnelaboratedNameMap().find("process");
            REQUIRE(process != destination.getStdPackage().getUnelaboratedNameMap().end());
            CHECK((*restored)->findForImport("process") == process->second);
        }
    }
}
