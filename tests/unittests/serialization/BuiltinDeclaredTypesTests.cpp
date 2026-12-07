// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeCodec.h"
#include "../../../source/serialization/NetCodec.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/SemanticCapture.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/types/NetType.h"

using namespace slang::serialization;
using namespace slang::serialization::detail;

TEST_CASE("Builtin declared types retain receiving ownership and never enter the local queue",
          "[slcu]") {
    Compilation first, second;
    auto firstSymbols = BuiltinSymbols::create(first);
    auto secondSymbols = BuiltinSymbols::create(second);
    REQUIRE(firstSymbols);
    REQUIRE(secondSymbols);
    auto source = BuiltinDeclaredTypes::create(*firstSymbols);
    auto destination = BuiltinDeclaredTypes::create(*secondSymbols);
    REQUIRE(source);
    REQUIRE(destination);
    REQUIRE(source->getCodes().size() == 81);
    CHECK_FALSE(BuiltinDeclaredTypes::create(BuiltinSymbols{}));
    std::vector<BuiltinReference> codes(firstSymbols->getCodes().begin(),
                                        firstSymbols->getCodes().end());
    codes.insert(codes.end(), source->getCodes().begin(), source->getCodes().end());
    ObjectTable table(1000, codes);
    REQUIRE(firstSymbols->bind(table));
    REQUIRE(source->bind(table));
    REQUIRE(source->bind(table));
    CHECK(table.size() == 0);
    CHECK(table.getIdentityCount() == 222);
    for (auto code : source->getCodes()) {
        Reference ref{ReferenceTag::Builtin, code.domain, code.code};
        auto producerType = source->resolve(ref);
        auto receiverType = destination->resolve(ref);
        REQUIRE(producerType);
        REQUIRE(receiverType);
        CHECK(producerType != receiverType);
        auto producerState = DeclaredTypeSnapshotAccess::capture(*producerType);
        auto receiverState = DeclaredTypeSnapshotAccess::capture(*receiverType);
        REQUIRE(producerState);
        REQUIRE(receiverState);
        CHECK(producerState->parent->kind == receiverState->parent->kind);
        CHECK(producerState->parent->name == receiverState->parent->name);
        auto owner = firstSymbols->find(*producerState->parent);
        REQUIRE(owner);
        CHECK(secondSymbols->resolve(*owner) == receiverState->parent);
        CHECK(source->find(*producerType) == ref);
        CHECK(destination->find(*receiverType) == ref);
        auto identity = table.reference(producerType);
        REQUIRE(identity);
        CHECK(*identity == ref);
        CHECK(table.size() == 0);
    }
    CHECK_FALSE(first.isFinalized());
    CHECK_FALSE(second.isFinalized());
    CHECK_FALSE(destination->resolve({ReferenceTag::Local, RecordDomain::Object, 20200}));
    CHECK_FALSE(destination->resolve({ReferenceTag::Builtin, RecordDomain::String, 20200}));
    CHECK_FALSE(destination->resolve({ReferenceTag::Builtin, RecordDomain::Object, 1}));
    CHECK_FALSE(destination->resolve({ReferenceTag::Builtin, RecordDomain::Object, UINT64_MAX}));
    auto variable = second.emplace<VariableSymbol>("v", SourceLocation{}, VariableLifetime::Static);
    CHECK_FALSE(destination->find(*variable->getDeclaredType()));
    ObjectTable local(1000, codes);
    REQUIRE(local.reference(&first.getWireNetType().declaredType));
    CHECK_FALSE(source->bind(local));
    ObjectTable untrusted;
    CHECK_FALSE(source->bind(untrusted));
    ObjectTable limited(0, codes);
    CHECK_FALSE(source->bind(limited));
}

TEST_CASE("Net declared type links restore canonical builtins without cloning their state",
          "[slcu]") {
    for (bool cached : {false, true}) {
        std::vector<byte> netBytes, typeBytes;
        {
            Compilation producer;
            auto symbols = BuiltinSymbols::create(producer);
            REQUIRE(symbols);
            auto types = BuiltinDeclaredTypes::create(*symbols);
            REQUIRE(types);
            std::vector<BuiltinReference> codes(symbols->getCodes().begin(),
                                                symbols->getCodes().end());
            codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
            ObjectTable table(1000, codes);
            REQUIRE(symbols->bind(table));
            REQUIRE(types->bind(table));
            auto net = producer.emplace<NetSymbol>("n", SourceLocation{},
                                                   producer.getWireNetType());
            if (cached) {
                net->setType(producer.getLogicType());
                net->isImplicit = true;
            }
            REQUIRE(table.reference(static_cast<const Symbol*>(net)));
            auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
                return StringId{1};
            };
            auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
                return LocationId{};
            };
            auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
                FAIL("no syntax needs scanning");
                return SyntaxId{};
            };
            auto symbol = [&](const Symbol& value) { return table.reference(&value); };
            auto declared = [&](const DeclaredType& value) { return table.reference(&value); };
            auto timing = [](const TimingControl&) -> nonstd::expected<Reference, std::string> {
                FAIL("delay must remain unresolved");
                return Reference{};
            };
            auto expression = [](const Expression&) -> nonstd::expected<Reference, std::string> {
                FAIL("initializer must remain unresolved");
                return Reference{};
            };
            auto dimensions =
                [](const VariableDimensions&) -> nonstd::expected<Reference, std::string> {
                FAIL("no dimension container exists");
                return Reference{};
            };
            auto netPayload = captureNet(producer, *net, {string, location, syntax, symbol},
                                         declared, timing, codes);
            REQUIRE(netPayload);
            auto encodedNet = encodeNetPayload(*netPayload, codes);
            REQUIRE(encodedNet);
            netBytes = std::move(*encodedNet);
            auto payload = captureDeclaredType(*net->getDeclaredType(),
                                               {symbol, declared, expression, dimensions, syntax,
                                                location, codes});
            REQUIRE(payload);
            CHECK(payload->hasLink);
            CHECK(payload->link.tag == ReferenceTag::Builtin);
            CHECK(payload->link.value ==
                  *WireEnum<BuiltinDeclaredType>::encode(BuiltinDeclaredType::NetWire));
            CHECK((payload->type.tag != ReferenceTag::Null) == cached);
            CHECK_FALSE(encodeDeclaredTypePayload(*payload));
            auto encodedType = encodeDeclaredTypePayload(*payload, codes);
            REQUIRE(encodedType);
            typeBytes = std::move(*encodedType);
            // Exactly the net and its embedded DeclaredType are local; the linked
            // builtin declaration is not captured as an additional local object.
            CHECK(table.size() == 2);
            auto library = [](const SourceLibrary&) -> nonstd::expected<Reference, std::string> {
                return nonstd::make_unexpected("unexpected library capture"s);
            };
            auto value = [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
                return nonstd::make_unexpected("unexpected constant capture"s);
            };
            auto tree = [](const SyntaxTree&) -> nonstd::expected<SyntaxTreeState, std::string> {
                return nonstd::make_unexpected("unexpected syntax tree capture"s);
            };
            auto anchor = [](const DimensionList&)
                -> nonstd::expected<std::optional<SyntaxFieldAnchor>, std::string> {
                return nonstd::make_unexpected("unexpected dimension capture"s);
            };
            SemanticCaptureContext context{string, location, syntax, library,
                                           value,  tree,     anchor, codes};
            std::vector<OwnedRecord> records;
            for (uint64_t id = 1; id <= table.size(); id++) {
                auto captured = captureSemanticObject(producer, table, ObjectId{id}, context);
                REQUIRE(captured);
                for (auto& record : *captured)
                    records.push_back(std::move(record));
            }
            CHECK(table.size() == 2);
            REQUIRE(records.size() == 3);
            std::vector<RecordInput> inputs;
            for (auto& record : records)
                inputs.push_back({record.kind, record.id, record.payload});
            auto image = writeRecordTables(inputs, {});
            REQUIRE(image);
            auto view = RecordTableView::read(*image);
            REQUIRE(view);
            CHECK(validateDeclaredTypeLinks(*view, codes));
            auto owners = indexDeclaredTypeOwners(*view, codes);
            REQUIRE(owners);
            REQUIRE(owners->size() == 1);
            CHECK(owners->front().declaredType == netPayload->declaredType);
        }
        Compilation destination;
        auto symbols = BuiltinSymbols::create(destination);
        REQUIRE(symbols);
        auto types = BuiltinDeclaredTypes::create(*symbols);
        REQUIRE(types);
        std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
        codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
        NetSymbol* net = nullptr;
        auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
            return "n"sv;
        };
        auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
            return SourceLocation{};
        };
        auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
        auto symbol = [&](const Reference& ref) -> const Symbol* {
            return ref == localReference(ObjectId{1}) ? net : symbols->resolve(ref);
        };
        auto declared = [&](const Reference& ref) { return types->resolve(ref); };
        auto timing = [](const Reference&) -> const TimingControl* { return nullptr; };
        auto expression = [](const Reference&) -> const Expression* { return nullptr; };
        auto dimensions = [](const Reference&) -> const VariableDimensions* { return nullptr; };
        auto netPayload = decodeNetPayload(netBytes, codes);
        REQUIRE(netPayload);
        auto snapshot = decodeNetSnapshot(*netPayload, {string, location, syntax, symbol}, timing,
                                          codes);
        REQUIRE(snapshot);
        auto restored = NetSnapshotAccess::restore(destination, *snapshot);
        REQUIRE(restored);
        net = *restored;
        auto payload = decodeDeclaredTypePayload(typeBytes, codes);
        REQUIRE(payload);
        DeclaredTypeRestoreContext context{symbol, declared, expression, dimensions,
                                           syntax, location, codes};
        auto state = decodeDeclaredTypeSnapshot(*payload, context);
        REQUIRE(state);
        CHECK(state->link == &destination.getWireNetType().declaredType);
        REQUIRE(DeclaredTypeSnapshotAccess::restore(*net->getDeclaredType(), *state));
        CHECK(net->getDeclaredType()->getLinkTarget() ==
              &destination.getWireNetType().declaredType);
        CHECK(net->isImplicit == cached);
        auto unit = CompilationUnitSnapshotAccess::restore(destination,
                                                           destination.getDefaultLibrary(), {});
        REQUIRE(unit);
        ScopeSnapshot scope;
        scope.members = {{net, 1}};
        scope.names.emplace_back("n", net);
        REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
        CHECK(&net->getType() == &destination.getLogicType());
        CHECK(net->getDeclaredType()->getLinkTarget() ==
              &destination.getWireNetType().declaredType);
        payload->link = {ReferenceTag::Builtin, RecordDomain::Object,
                         *WireEnum<BuiltinSymbol>::encode(BuiltinSymbol::Logic)};
        CHECK_FALSE(decodeDeclaredTypeSnapshot(*payload, context));
        payload->link.value = UINT64_MAX;
        CHECK_FALSE(decodeDeclaredTypeSnapshot(*payload, context));
    }
}
