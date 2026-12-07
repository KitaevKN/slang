// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/ForwardingTypedefCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Forward typedef records preserve optional visibility and restrictions", "[slcu]") {
    ForwardingTypedefPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::ForwardingTypedef);
    value.common.name = StringId{1};
    value.next = localReference(ObjectId{UINT64_MAX});
    for (uint32_t restriction = 1; restriction <= 6; restriction++) {
        for (uint32_t visibility = 0; visibility <= 3; visibility++) {
            value.restriction = restriction;
            value.visibility = visibility;
            auto bytes = encodeForwardingTypedefPayload(value);
            REQUIRE(bytes);
            auto decoded = decodeForwardingTypedefPayload(*bytes);
            REQUIRE(decoded);
            CHECK(decoded->restriction == restriction);
            CHECK(decoded->visibility == visibility);
            CHECK(decoded->next == value.next);
            for (size_t size = 0; size < bytes->size(); size++)
                CHECK_FALSE(validateForwardingTypedefPayload(std::span(*bytes).first(size)));
            bytes->push_back(byte{0});
            CHECK_FALSE(validateForwardingTypedefPayload(*bytes));
        }
    }
    value.visibility = 4;
    CHECK_FALSE(encodeForwardingTypedefPayload(value));
    value.visibility = 0;
    value.restriction = 0;
    CHECK_FALSE(encodeForwardingTypedefPayload(value));
    value.restriction = 7;
    CHECK_FALSE(encodeForwardingTypedefPayload(value));
    value.restriction = 1;
    value.next = {ReferenceTag::Builtin, RecordDomain::Object, 1};
    CHECK_FALSE(encodeForwardingTypedefPayload(value));
    value.next = {ReferenceTag::External, RecordDomain::Object, UINT64_MAX};
    CHECK(encodeForwardingTypedefPayload(value));
    value.next = {};
    CHECK(encodeForwardingTypedefPayload(value));
    value.common.attributes = {localReference(ObjectId{9})};
    auto bytes = encodeForwardingTypedefPayload(value);
    REQUIRE(bytes);
    CHECK_FALSE(decodeForwardingTypedefPayload(*bytes, 0));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TypeAlias);
    CHECK_FALSE(encodeForwardingTypedefPayload(value));
}

TEST_CASE("Forward typedef byte restore preserves preallocated chain identities", "[slcu]") {
    auto tree = SyntaxTree::fromText("typedef struct T;");
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> nodes;
    std::vector<SourceLocation> locations;
    std::vector<std::vector<byte>> records;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto first = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(first);
        REQUIRE(first->kind == SymbolKind::ForwardingTypedef);
        auto& head = first->as<ForwardingTypedefSymbol>();
        auto tail = producer.emplace<ForwardingTypedefSymbol>("T", SourceLocation{},
                                                              ForwardTypeRestriction::Struct);
        tail->visibility = Visibility::Protected;
        head.addForwardDecl(*tail);
        auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(text);
            return StringId{strings.size()};
        };
        auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
            locations.push_back(value);
            return LocationId{locations.size()};
        };
        auto syntax = [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
            nodes.push_back(&node);
            return SyntaxId{nodes.size()};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            REQUIRE(&value == tail);
            return localReference(ObjectId{2});
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        for (auto item : {&head, static_cast<const ForwardingTypedefSymbol*>(tail)}) {
            auto payload = captureForwardingTypedef(producer, *item, context);
            REQUIRE(payload);
            auto bytes = encodeForwardingTypedefPayload(*payload);
            REQUIRE(bytes);
            records.push_back(std::move(*bytes));
        }
        CHECK_FALSE(captureForwardingTypedef(producer, head, context, 100, 0));
        auto missing = [](const Symbol&) -> nonstd::expected<Reference, std::string> {
            return Reference{};
        };
        CHECK_FALSE(captureForwardingTypedef(producer, head, {string, location, syntax, missing}));
    }
    Compilation destination;
    auto head = destination.emplace<ForwardingTypedefSymbol>("", SourceLocation{},
                                                             ForwardTypeRestriction::None);
    auto tail = destination.emplace<ForwardingTypedefSymbol>("", SourceLocation{},
                                                             ForwardTypeRestriction::None);
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        return strings.at(size_t(id.value - 1));
    };
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        return locations.at(size_t(id.value - 1));
    };
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        return id.value && id.value <= nodes.size() ? nodes[size_t(id.value - 1)] : nullptr;
    };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref == localReference(ObjectId{2}) ? tail : nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto payload = decodeForwardingTypedefPayload(records[0]);
    REQUIRE(payload);
    auto snapshot = decodeForwardingTypedefSnapshot(*payload, context);
    REQUIRE(snapshot);
    REQUIRE(ForwardingTypedefSnapshotAccess::restore(destination, *head, *snapshot));
    CHECK(head->getNextForwardDecl() == tail);
    CHECK(head->name == "T");
    CHECK(head->typeRestriction == ForwardTypeRestriction::Struct);
    CHECK_FALSE(head->visibility);
    CHECK(head->getSyntax() == &tree->root());
    CHECK(tail->name.empty());
    CHECK_FALSE(ForwardingTypedefSnapshotAccess::restore(destination, *head, *snapshot));
    auto tailPayload = decodeForwardingTypedefPayload(records[1]);
    REQUIRE(tailPayload);
    auto tailSnapshot = decodeForwardingTypedefSnapshot(*tailPayload, context);
    REQUIRE(tailSnapshot);
    REQUIRE(ForwardingTypedefSnapshotAccess::restore(destination, *tail, *tailSnapshot));
    CHECK(tail->visibility == Visibility::Protected);
    CHECK(tail->getNextForwardDecl() == nullptr);
    CHECK(head->getNextForwardDecl() == tail);
    payload->next = localReference(ObjectId{99});
    CHECK_FALSE(decodeForwardingTypedefSnapshot(*payload, context));
    payload->next = localReference(ObjectId{2});
    auto wrong = [&](const Reference&) -> const Symbol* { return &destination.getIntType(); };
    CHECK_FALSE(decodeForwardingTypedefSnapshot(*payload, {string, location, syntax, wrong}));
}

TEST_CASE("Forward typedef native restore validates enum syntax and receiving ownership",
          "[slcu]") {
    Compilation destination;
    ForwardingTypedefSnapshot state;
    state.common.kind = SymbolKind::ForwardingTypedef;
    state.common.name = "T";
    for (auto restriction :
         {ForwardTypeRestriction::None, ForwardTypeRestriction::Enum,
          ForwardTypeRestriction::Struct, ForwardTypeRestriction::Union,
          ForwardTypeRestriction::Class, ForwardTypeRestriction::InterfaceClass}) {
        state.restriction = restriction;
        for (auto visibility :
             {std::optional<Visibility>{}, std::optional{Visibility::Public},
              std::optional{Visibility::Protected}, std::optional{Visibility::Local}}) {
            state.visibility = visibility;
            auto symbol = ForwardingTypedefSnapshotAccess::restore(destination, state);
            REQUIRE(symbol);
            auto saved = ForwardingTypedefSnapshotAccess::capture(destination, **symbol);
            CHECK(saved.restriction == restriction);
            CHECK(saved.visibility == visibility);
            CHECK(saved.common.name == "T");
        }
    }
    state.restriction = ForwardTypeRestriction(255);
    CHECK_FALSE(ForwardingTypedefSnapshotAccess::restore(destination, state));
    state.restriction = ForwardTypeRestriction::None;
    state.visibility = Visibility(255);
    CHECK_FALSE(ForwardingTypedefSnapshotAccess::restore(destination, state));
    state.visibility.reset();
    auto tree = SyntaxTree::fromText("int x;");
    state.common.syntax = &tree->root();
    CHECK_FALSE(ForwardingTypedefSnapshotAccess::restore(destination, state));
    state.common.syntax = nullptr;
    auto target = destination.emplace<ForwardingTypedefSymbol>("", SourceLocation{},
                                                               ForwardTypeRestriction::None);
    state.next = target;
    CHECK_FALSE(ForwardingTypedefSnapshotAccess::restore(destination, *target, state));
    Compilation foreign;
    auto unit = CompilationUnitSnapshotAccess::restore(foreign, foreign.getDefaultLibrary(), {});
    REQUIRE(unit);
    auto other = foreign.emplace<ForwardingTypedefSymbol>("T", SourceLocation{},
                                                          ForwardTypeRestriction::None);
    other->setParent(**unit);
    state.next = other;
    CHECK_FALSE(ForwardingTypedefSnapshotAccess::restore(destination, state));
    CHECK(target->getNextForwardDecl() == nullptr);
    CHECK(target->name.empty());
}
