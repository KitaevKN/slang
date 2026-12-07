// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinSymbols.h"
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/ClassSymbols.h"
#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/NetType.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization;
using namespace slang::serialization::detail;

TEST_CASE("Builtin symbol codes resolve to receiving canonical objects without finalizing",
          "[slcu]") {
    Compilation first;
    Compilation second;
    auto source = BuiltinSymbols::create(first);
    auto destination = BuiltinSymbols::create(second);
    REQUIRE(source);
    REQUIRE(destination);
    REQUIRE(source->getCodes().size() == 141);
    REQUIRE(destination->getCodes().size() == source->getCodes().size());
    for (auto code : source->getCodes()) {
        Reference ref{ReferenceTag::Builtin, code.domain, code.code};
        auto producerSymbol = source->resolve(ref);
        auto receiverSymbol = destination->resolve(ref);
        REQUIRE(producerSymbol);
        REQUIRE(receiverSymbol);
        CHECK(producerSymbol->kind == receiverSymbol->kind);
        CHECK(producerSymbol->name == receiverSymbol->name);
        auto roundTrip = source->find(*producerSymbol);
        REQUIRE(roundTrip);
        CHECK(*roundTrip == ref);
        REQUIRE(validateReference(ref, RecordDomain::Object, false, destination->getCodes()));
        if (producerSymbol->kind == SymbolKind::Root ||
            producerSymbol->kind == SymbolKind::NetType ||
            producerSymbol->kind == SymbolKind::Package ||
            producerSymbol->kind == SymbolKind::Primitive ||
            producerSymbol->kind == SymbolKind::PrimitivePort ||
            producerSymbol->kind == SymbolKind::ClassType ||
            producerSymbol->kind == SymbolKind::GenericClassDef ||
            producerSymbol->kind == SymbolKind::Subroutine)
            CHECK(producerSymbol != receiverSymbol);
    }
    auto resolve = [&](BuiltinSymbol code) {
        return destination->resolve(
            {ReferenceTag::Builtin, RecordDomain::Object, *WireEnum<BuiltinSymbol>::encode(code)});
    };
    CHECK(resolve(BuiltinSymbol::Int) == &second.getIntType());
    CHECK(resolve(BuiltinSymbol::NetWire) == &second.getWireNetType());
    CHECK(resolve(BuiltinSymbol::Std) == &second.getStdPackage());
    CHECK(resolve(BuiltinSymbol::GateAnd) == second.getGateType("and"));
    CHECK(resolve(BuiltinSymbol::Root) == &CompilationRegistrationSnapshotAccess::getRoot(second));
    CHECK_FALSE(destination->resolve({ReferenceTag::Builtin, RecordDomain::Object, UINT64_MAX}));
    CHECK_FALSE(destination->resolve({ReferenceTag::Local, RecordDomain::Object, 1}));
    CHECK_FALSE(destination->resolve({ReferenceTag::Builtin, RecordDomain::Library, 1}));
    // Snapshot capture rejects a finalized Compilation, so these assertions also
    // establish that building and querying the catalogue did not call getRoot().
    REQUIRE(CompilationRegistrationSnapshotAccess::capture(first));
    REQUIRE(CompilationRegistrationSnapshotAccess::capture(second));
}

TEST_CASE("Builtin symbol catalogue seeds the shared object identity queue", "[slcu]") {
    Compilation compilation;
    auto catalog = BuiltinSymbols::create(compilation);
    REQUIRE(catalog);
    ObjectTable table(catalog->getCodes().size() + 1, catalog->getCodes());
    REQUIRE(catalog->bind(table));
    REQUIRE(catalog->bind(table));
    CHECK(table.size() == 0);
    CHECK(table.getIdentityCount() == catalog->getCodes().size());
    auto type = table.reference(&compilation.getIntType());
    REQUIRE(type);
    CHECK(type->tag == ReferenceTag::Builtin);
    CHECK(catalog->resolve(*type) == &compilation.getIntType());
    auto root = table.reference(&CompilationRegistrationSnapshotAccess::getRoot(compilation));
    REQUIRE(root);
    CHECK(root->tag == ReferenceTag::Builtin);
    auto variable = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                        VariableLifetime::Static);
    CHECK_FALSE(catalog->find(*variable));
    auto local = table.reference(variable);
    REQUIRE(local);
    CHECK(local->tag == ReferenceTag::Local);
    CHECK(local->value == 1);
    CHECK(table.size() == 1);
    CHECK_FALSE(table.reference(variable->getDeclaredType().get()));
    ObjectTable untrusted;
    CHECK_FALSE(catalog->bind(untrusted));
    CHECK(untrusted.getIdentityCount() == 0);
    // Gate ports resolve through checked parent / ordinal selectors.
    auto gate = compilation.getGateType("and");
    REQUIRE(gate);
    REQUIRE(!gate->ports.empty());
    auto port = catalog->find(*gate->ports[0]);
    REQUIRE(port);
    CHECK(catalog->resolve(*port) == gate->ports[0]);
}

TEST_CASE("Builtin gate port selection checks native shape before assigning identities", "[slcu]") {
    Compilation compilation;
    auto gate = compilation.getGateType("and");
    REQUIRE(gate);
    REQUIRE(gate->ports.size() == 2);
    auto port = const_cast<PrimitivePortSymbol*>(gate->ports[0]);
    auto direction = port->direction;
    port->direction = PrimitivePortDirection::In;
    CHECK_FALSE(BuiltinSymbols::create(compilation));
    port->direction = direction;
    auto mutableGate = const_cast<PrimitiveSymbol*>(gate);
    auto ports = mutableGate->ports;
    mutableGate->ports = ports.first(1);
    CHECK_FALSE(BuiltinSymbols::create(compilation));
    mutableGate->ports = ports;
    auto kind = mutableGate->primitiveKind;
    mutableGate->primitiveKind = PrimitiveSymbol::UserDefined;
    CHECK_FALSE(BuiltinSymbols::create(compilation));
    mutableGate->primitiveKind = kind;
    REQUIRE(BuiltinSymbols::create(compilation));
}

TEST_CASE("Builtin generic std definitions retain receiving callbacks without eager specialization",
          "[slcu]") {
    Compilation compilation;
    auto& names = compilation.getStdPackage().getUnelaboratedNameMap();
    auto& mailbox = names.at("mailbox")->as<GenericClassDefSymbol>();
    auto& weak = names.at("weak_reference")->as<GenericClassDefSymbol>();
    CHECK(mailbox.numSpecializations() == 0);
    CHECK(weak.numSpecializations() == 0);
    auto catalog = BuiltinSymbols::create(compilation);
    REQUIRE(catalog);
    CHECK(mailbox.numSpecializations() == 0);
    CHECK(weak.numSpecializations() == 0);
    auto ref = catalog->find(mailbox);
    REQUIRE(ref);
    CHECK(ref->value == *WireEnum<BuiltinSymbol>::encode(BuiltinSymbol::StdMailbox));
    auto restored = catalog->resolve(*ref);
    REQUIRE(restored);
    CHECK(restored == &mailbox);
    auto specialization = restored->as<GenericClassDefSymbol>().getDefaultSpecialization(
        compilation.getStdPackage());
    REQUIRE(specialization);
    CHECK(mailbox.numSpecializations() == 1);
    CHECK(weak.numSpecializations() == 0);
    CHECK(specialization->as<ClassType>().find("put"));
    CHECK(specialization->as<ClassType>().find("get"));
    // Specialization identity is a separate deferred-result requirement.
    CHECK_FALSE(catalog->find(*specialization));
}
