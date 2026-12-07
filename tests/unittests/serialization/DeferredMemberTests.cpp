// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeferredMemberCodec.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Deferred member restore preserves reserved scope indices and later expansion",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("module m; assign a=1, b=2; endmodule");
    REQUIRE(tree->diagnostics().empty());
    auto node = tree->root().as<ModuleDeclarationSyntax>().members[0];
    ScopeSnapshot savedScope;
    std::vector<std::pair<SymbolKind, uint32_t>> expected;
    std::vector<byte> bytes;
    {
        Compilation producer;
        auto unit = CompilationUnitSnapshotAccess::restore(producer, producer.getDefaultLibrary(),
                                                           {});
        REQUIRE(unit);
        auto before = producer.emplace<VariableSymbol>("a", SourceLocation{},
                                                       VariableLifetime::Static);
        auto after = producer.emplace<VariableSymbol>("b", SourceLocation{},
                                                      VariableLifetime::Static);
        (*unit)->addMember(*before);
        (*unit)->addMembers(*node);
        (*unit)->addMember(*after);
        savedScope = ScopeSnapshotAccess::capture(**unit);
        REQUIRE(savedScope.members.size() == 3);
        REQUIRE(savedScope.needsElaboration);
        auto deferred = savedScope.members[1].symbol;
        REQUIRE(deferred->kind == SymbolKind::DeferredMember);
        CHECK(savedScope.members[1].index > savedScope.members[0].index + 1);
        auto native = DeferredMemberSnapshotAccess::capture(producer, *deferred);
        REQUIRE(native);
        CHECK(native->node == node);
        CHECK(native->common.syntax == nullptr);
        auto string = [](std::string_view text) -> nonstd::expected<StringId, std::string> {
            CHECK(text.empty());
            return StringId{1};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [&](const SyntaxNode& value) -> nonstd::expected<SyntaxId, std::string> {
            CHECK(&value == node);
            return SyntaxId{1};
        };
        auto symbol = [](const Symbol&) -> nonstd::expected<Reference, std::string> {
            FAIL("fixture has no attributes");
            return Reference{};
        };
        auto payload = captureDeferredMember(producer, *deferred,
                                             {string, location, syntax, symbol});
        REQUIRE(payload);
        auto encoded = encodeDeferredMemberPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
        CHECK(ScopeSnapshotAccess::capture(**unit).needsElaboration);
        CHECK_FALSE(DeferredMemberSnapshotAccess::capture(producer, *before));
        for (auto& member : (*unit)->members())
            expected.emplace_back(member.kind, uint32_t(member.getIndex()));
        CHECK(expected.size() == 4);
        CHECK(uint32_t(after->getIndex()) == savedScope.members.back().index);
    }
    Compilation destination;
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        return std::string_view{};
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    bool missing = false;
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        return !missing && id.value == 1 ? node : nullptr;
    };
    auto symbol = [](const Reference&) -> const Symbol* { return nullptr; };
    auto payload = decodeDeferredMemberPayload(bytes);
    REQUIRE(payload);
    missing = true;
    CHECK_FALSE(restoreDeferredMember(destination, *payload, {string, location, syntax, symbol}));
    missing = false;
    auto restored = restoreDeferredMember(destination, *payload,
                                          {string, location, syntax, symbol});
    REQUIRE(restored);
    CHECK((*restored)->getParentScope() == nullptr);
    auto native = DeferredMemberSnapshotAccess::capture(destination, **restored);
    REQUIRE(native);
    CHECK(native->node == node);
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    auto before = destination.emplace<VariableSymbol>("a", SourceLocation{},
                                                      VariableLifetime::Static);
    auto after = destination.emplace<VariableSymbol>("b", SourceLocation{},
                                                     VariableLifetime::Static);
    savedScope.members[0].symbol = before;
    savedScope.members[1].symbol = *restored;
    savedScope.members[2].symbol = after;
    for (auto& [name, target] : savedScope.names)
        target = name == "a" ? before : after;
    REQUIRE(ScopeSnapshotAccess::restore(**unit, savedScope));
    auto checkpoint = ScopeSnapshotAccess::capture(**unit);
    REQUIRE(checkpoint.members.size() == 3);
    for (size_t i = 0; i < checkpoint.members.size(); i++)
        CHECK(checkpoint.members[i].index == savedScope.members[i].index);
    CHECK(checkpoint.needsElaboration);
    std::vector<std::pair<SymbolKind, uint32_t>> actual;
    for (auto& member : (*unit)->members())
        actual.emplace_back(member.kind, uint32_t(member.getIndex()));
    CHECK(actual == expected);
    CHECK_FALSE(ScopeSnapshotAccess::capture(**unit).needsElaboration);
    CHECK(uint32_t(after->getIndex()) == savedScope.members.back().index);
    auto wrongTree = SyntaxTree::fromText("1+2");
    native->node = &wrongTree->root();
    CHECK_FALSE(DeferredMemberSnapshotAccess::restore(destination, *native));
    native->node = nullptr;
    CHECK_FALSE(DeferredMemberSnapshotAccess::restore(destination, *native));
}

TEST_CASE("Deferred member records reject null syntax wrong symbols and truncation", "[slcu]") {
    DeferredMemberPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::DeferredMember);
    value.common.name = StringId{1};
    value.node = SyntaxId{UINT64_MAX};
    auto bytes = encodeDeferredMemberPayload(value);
    REQUIRE(bytes);
    auto decoded = decodeDeferredMemberPayload(*bytes);
    REQUIRE(decoded);
    CHECK(decoded->node == value.node);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateDeferredMemberPayload(std::span(*bytes).first(size)));
    auto invalid = *bytes;
    invalid.push_back(byte{0});
    CHECK_FALSE(validateDeferredMemberPayload(invalid));
    value.node = {};
    CHECK_FALSE(encodeDeferredMemberPayload(value));
    value.node = SyntaxId{1};
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    CHECK_FALSE(encodeDeferredMemberPayload(value));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::DeferredMember);
    value.common.attributes.push_back(localReference(ObjectId{2}));
    bytes = encodeDeferredMemberPayload(value);
    REQUIRE(bytes);
    CHECK_FALSE(decodeDeferredMemberPayload(*bytes, 0));
}
