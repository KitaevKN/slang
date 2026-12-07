// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeRecords.h"
#include "../../../source/serialization/MethodPrototypeCodec.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/SubroutineCodec.h"
#include "../../../source/serialization/SyntaxTreeCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/Statement.h"
#include "slang/ast/symbols/BlockSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Method prototype records retain caches and validate framing and embedded ownership",
          "[slcu]") {
    CHECK(isScopeRecordKind(RecordKind::MethodPrototype));
    MethodPrototypePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::MethodPrototype);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.declaredType = ObjectId{UINT64_MAX};
    value.subroutineKind = 1;
    value.visibility = 3;
    value.flags = (1u << 17) - 1;
    value.arguments = {localReference(ObjectId{3}), localReference(ObjectId{3})};
    value.externImplementations = {localReference(ObjectId{4})};
    value.overrides = localReference(ObjectId{7});
    for (unsigned cache = 0; cache < 4; cache++) {
        value.subroutineInitialized = cache != 0;
        value.needsMatchCheck = cache == 3;
        value.subroutine = cache >= 2 ? localReference(ObjectId{4}) : Reference{};
        auto bytes = encodeMethodPrototypePayload(value);
        REQUIRE(bytes);
        auto decoded = decodeMethodPrototypePayload(*bytes, {}, 4);
        REQUIRE(decoded);
        CHECK(decoded->common == value.common);
        CHECK(decoded->declaredType == value.declaredType);
        CHECK(decoded->subroutineKind == value.subroutineKind);
        CHECK(decoded->visibility == value.visibility);
        CHECK(decoded->flags == value.flags);
        CHECK(decoded->subroutineInitialized == value.subroutineInitialized);
        CHECK(decoded->needsMatchCheck == value.needsMatchCheck);
        CHECK(decoded->subroutine == value.subroutine);
        CHECK(decoded->arguments == value.arguments);
        CHECK(decoded->externImplementations == value.externImplementations);
        CHECK(decoded->overrides == value.overrides);
        CHECK_FALSE(decodeMethodPrototypePayload(*bytes, {}, 3));
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateMethodPrototypePayload(std::span(*bytes).first(size)));
        auto offset = 8 + encodeSymbolPayload(value.common)->size() + 8 + 12;
        auto bad = *bytes;
        bad[offset] = byte{3};
        CHECK_FALSE(validateMethodPrototypePayload(bad));
        bad = *bytes;
        bad[offset + 2] = byte{1};
        CHECK_FALSE(validateMethodPrototypePayload(bad));
        bytes->push_back(byte{0});
        CHECK_FALSE(validateMethodPrototypePayload(*bytes));
    }
    auto valid = value;
    for (auto field : {&value.subroutineKind, &value.visibility}) {
        auto saved = *field;
        *field = UINT32_MAX;
        CHECK_FALSE(encodeMethodPrototypePayload(value));
        *field = saved;
    }
    value.flags = 1u << 17;
    CHECK_FALSE(encodeMethodPrototypePayload(value));
    value = valid;
    value.arguments[0] = {};
    CHECK_FALSE(encodeMethodPrototypePayload(value));
    value = valid;
    value.externImplementations[0] = {};
    CHECK_FALSE(encodeMethodPrototypePayload(value));
    value = valid;
    value.declaredType = {};
    CHECK_FALSE(encodeMethodPrototypePayload(value));
    value = valid;
    const BuiltinReference builtin{RecordDomain::Object, 99};
    value.overrides = {ReferenceTag::Builtin, RecordDomain::Object, 99};
    auto bytes = encodeMethodPrototypePayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateMethodPrototypePayload(*bytes));
    CHECK_FALSE(decodeMethodPrototypePayload(*bytes));
    CHECK(decodeMethodPrototypePayload(*bytes, std::span(&builtin, 1)));
    value.subroutineInitialized = false;
    CHECK_FALSE(encodeMethodPrototypePayload(value, std::span(&builtin, 1)));
    value = valid;
    value.subroutine = {};
    CHECK_FALSE(encodeMethodPrototypePayload(value));
    value = valid;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Package);
    CHECK_FALSE(encodeMethodPrototypePayload(value));

    DeclaredTypePayload declared;
    declared.parent = localReference(ObjectId{1});
    std::vector<OwnedRecord> records = {
        {RecordKind::MethodPrototype, 1, *encodeMethodPrototypePayload(valid)},
        {RecordKind::DeclaredType, UINT64_MAX, *encodeDeclaredTypePayload(declared)}};
    auto index = [&](uint64_t maxOwners, uint64_t maxEntries) {
        std::vector<RecordInput> inputs;
        for (auto& record : records)
            inputs.push_back({record.kind, record.id, record.payload});
        auto image = writeRecordTables(inputs, {});
        REQUIRE(image);
        auto view = RecordTableView::read(*image);
        REQUIRE(view);
        return indexDeclaredTypeOwners(*view, {}, maxOwners, maxEntries);
    };
    auto owners = index(1, 4);
    REQUIRE(owners);
    REQUIRE(owners->size() == 1);
    CHECK(owners->front().declaredType == valid.declaredType);
    CHECK_FALSE(index(0, 4));
    CHECK_FALSE(index(1, 3));
    declared.parent = localReference(ObjectId{2});
    records[1].payload = *encodeDeclaredTypePayload(declared);
    CHECK_FALSE(index(1, 4));
    records.pop_back();
    CHECK_FALSE(index(1, 4));
}

TEST_CASE("Method prototype bytes preserve caches and preallocated subroutine cycles", "[slcu]") {
    struct Referents {
        MethodPrototypeSymbol* prototype;
        SubroutineSymbol* method;
        FormalArgumentSymbol* argument;
    };
    auto allocate = [](Compilation& compilation) {
        return Referents{compilation.emplace<MethodPrototypeSymbol>(
                             compilation, "f", SourceLocation{}, SubroutineKind::Function,
                             Visibility::Public, MethodFlags::None),
                         compilation.emplace<SubroutineSymbol>(compilation, "f", SourceLocation{},
                                                               VariableLifetime::Automatic,
                                                               SubroutineKind::Function),
                         compilation.emplace<FormalArgumentSymbol>("arg", SourceLocation{},
                                                                   ArgumentDirection::In,
                                                                   VariableLifetime::Automatic)};
    };
    for (unsigned cache = 0; cache < 4; cache++) {
        std::vector<byte> prototypeBytes, methodBytes;
        {
            Compilation producer;
            auto refs = allocate(producer);
            MethodPrototypeSnapshot prototype;
            prototype.common.kind = SymbolKind::MethodPrototype;
            prototype.common.name = "f";
            prototype.flags = MethodFlags::Virtual | MethodFlags::Pure;
            prototype.arguments = {refs.argument, refs.argument};
            prototype.externImplementations = {refs.method, refs.method};
            prototype.needsMatchCheck = cache == 3;
            if (cache)
                prototype.subroutine = cache >= 2 ? refs.method : nullptr;
            REQUIRE(MethodPrototypeSnapshotAccess::restore(producer, *refs.prototype, prototype));
            SubroutineSnapshot method;
            method.common.kind = SymbolKind::Subroutine;
            method.common.name = "f";
            method.defaultLifetime = VariableLifetime::Automatic;
            method.prototype = refs.prototype;
            REQUIRE(SubroutineSnapshotAccess::restore(producer, *refs.method, method));
            auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
                return StringId{1};
            };
            auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
                return LocationId{};
            };
            auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
                FAIL("unexpected syntax edge");
                return SyntaxId{};
            };
            auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
                if (&value == refs.prototype)
                    return localReference(ObjectId{1});
                if (&value == refs.method)
                    return localReference(ObjectId{2});
                REQUIRE(&value == refs.argument);
                return localReference(ObjectId{3});
            };
            auto declaredType =
                [&](const DeclaredType& type) -> nonstd::expected<Reference, std::string> {
                return localReference(
                    ObjectId{&type == &refs.prototype->declaredReturnType ? 4u : 5u});
            };
            auto statement = [](const Statement&) -> nonstd::expected<Reference, std::string> {
                FAIL("unexpected statement edge");
                return Reference{};
            };
            SymbolCaptureContext context{string, location, syntax, symbol};
            auto payload = captureMethodPrototype(producer, *refs.prototype, context, declaredType);
            REQUIRE(payload);
            prototypeBytes = *encodeMethodPrototypePayload(*payload);
            CHECK_FALSE(
                captureMethodPrototype(producer, *refs.prototype, context, declaredType, {}, 3));
            CHECK_FALSE(
                captureMethodPrototype(producer, *refs.prototype, context, declaredType, {}, 4, 0));
            auto subroutine = captureSubroutine(producer, *refs.method, context, declaredType,
                                                statement);
            REQUIRE(subroutine);
            methodBytes = *encodeSubroutinePayload(*subroutine);
        }
        Compilation destination;
        auto refs = allocate(destination);
        auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
            return "f"sv;
        };
        auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
            return SourceLocation{};
        };
        auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
        auto symbol = [&](const Reference& ref) -> const Symbol* {
            if (ref == localReference(ObjectId{1}))
                return refs.prototype;
            if (ref == localReference(ObjectId{2}))
                return refs.method;
            if (ref == localReference(ObjectId{3}))
                return refs.argument;
            return nullptr;
        };
        auto statement = [](const Reference&) -> const Statement* { return nullptr; };
        SymbolRestoreContext context{string, location, syntax, symbol};
        auto payload = decodeMethodPrototypePayload(prototypeBytes);
        REQUIRE(payload);
        auto prototype = decodeMethodPrototypeSnapshot(*payload, context, {}, 4);
        REQUIRE(prototype);
        auto methodPayload = decodeSubroutinePayload(methodBytes);
        REQUIRE(methodPayload);
        auto method = decodeSubroutineSnapshot(*methodPayload, context, statement);
        REQUIRE(method);
        // Both identities exist before either record publishes its references.
        REQUIRE(MethodPrototypeSnapshotAccess::restore(destination, *refs.prototype, *prototype));
        REQUIRE(SubroutineSnapshotAccess::restore(destination, *refs.method, *method));
        auto restored = MethodPrototypeSnapshotAccess::capture(destination, *refs.prototype);
        REQUIRE(restored);
        CHECK(restored->subroutine.has_value() == (cache != 0));
        if (cache)
            CHECK(*restored->subroutine == (cache >= 2 ? refs.method : nullptr));
        CHECK(restored->needsMatchCheck == (cache == 3));
        CHECK(restored->arguments ==
              std::vector<const FormalArgumentSymbol*>{refs.argument, refs.argument});
        CHECK(restored->externImplementations ==
              std::vector<const SubroutineSymbol*>{refs.method, refs.method});
        CHECK(refs.method->getPrototype() == refs.prototype);
        CHECK_FALSE(decodeMethodPrototypeSnapshot(*payload, context, {}, 3));
        for (auto field :
             {&payload->overrides, &payload->arguments[0], &payload->externImplementations[0]}) {
            auto saved = *field;
            *field = localReference(ObjectId{99});
            CHECK_FALSE(decodeMethodPrototypeSnapshot(*payload, context));
            *field = localReference(ObjectId{field == &payload->arguments[0] ? 2u : 3u});
            CHECK_FALSE(decodeMethodPrototypeSnapshot(*payload, context));
            *field = saved;
        }
    }
}
