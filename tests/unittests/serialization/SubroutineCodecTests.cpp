// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/SubroutineCodec.h"
#include "../../../source/serialization/SyntaxTreeCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/Statement.h"
#include "slang/ast/symbols/BlockSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Subroutine records retain caches and validate framing and embedded ownership",
          "[slcu]") {
    CHECK(isScopeRecordKind(RecordKind::Subroutine));
    SubroutinePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Subroutine);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.declaredType = ObjectId{UINT64_MAX};
    value.lifetime = 2;
    value.subroutineKind = 1;
    value.visibility = 3;
    value.flags = (1u << 17) - 1;
    value.outOfBlockIndex = UINT32_MAX;
    value.arguments = {localReference(ObjectId{3}), localReference(ObjectId{3})};
    value.blocks = {localReference(ObjectId{4})};
    value.returnVariable = value.thisVariable = localReference(ObjectId{5});
    value.body = localReference(ObjectId{6});
    value.overrides = localReference(ObjectId{7});
    value.prototype = localReference(ObjectId{8});
    for (unsigned cache = 0; cache < 3; cache++) {
        value.hasOutputArguments.reset();
        if (cache)
            value.hasOutputArguments = cache == 2;
        auto bytes = encodeSubroutinePayload(value);
        REQUIRE(bytes);
        auto decoded = decodeSubroutinePayload(*bytes, {}, 4);
        REQUIRE(decoded);
        CHECK(decoded->common == value.common);
        CHECK(decoded->declaredType == value.declaredType);
        CHECK(decoded->lifetime == value.lifetime);
        CHECK(decoded->subroutineKind == value.subroutineKind);
        CHECK(decoded->visibility == value.visibility);
        CHECK(decoded->flags == value.flags);
        CHECK(decoded->outOfBlockIndex == UINT32_MAX);
        CHECK(decoded->hasOutputArguments == value.hasOutputArguments);
        CHECK(decoded->arguments == value.arguments);
        CHECK(decoded->blocks == value.blocks);
        CHECK(decoded->returnVariable == value.returnVariable);
        CHECK(decoded->thisVariable == value.thisVariable);
        CHECK(decoded->body == value.body);
        CHECK(decoded->overrides == value.overrides);
        CHECK(decoded->prototype == value.prototype);
        CHECK_FALSE(decodeSubroutinePayload(*bytes, {}, 3));
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateSubroutinePayload(std::span(*bytes).first(size)));
        auto offset = 8 + encodeSymbolPayload(value.common)->size() + 8 + 20;
        auto bad = *bytes;
        bad[offset] = byte{3};
        CHECK_FALSE(validateSubroutinePayload(bad));
        bad = *bytes;
        bad[offset + 1] = byte{1};
        CHECK_FALSE(validateSubroutinePayload(bad));
        bytes->push_back(byte{0});
        CHECK_FALSE(validateSubroutinePayload(*bytes));
    }
    auto valid = value;
    for (auto field : {&value.lifetime, &value.subroutineKind, &value.visibility}) {
        auto saved = *field;
        *field = UINT32_MAX;
        CHECK_FALSE(encodeSubroutinePayload(value));
        *field = saved;
    }
    value.flags = 1u << 17;
    CHECK_FALSE(encodeSubroutinePayload(value));
    value = valid;
    value.arguments[0] = {};
    CHECK_FALSE(encodeSubroutinePayload(value));
    value = valid;
    value.blocks[0] = {};
    CHECK_FALSE(encodeSubroutinePayload(value));
    value = valid;
    value.declaredType = {};
    CHECK_FALSE(encodeSubroutinePayload(value));
    value = valid;
    const BuiltinReference builtin{RecordDomain::Object, 99};
    value.overrides = {ReferenceTag::Builtin, RecordDomain::Object, 99};
    auto bytes = encodeSubroutinePayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateSubroutinePayload(*bytes));
    CHECK_FALSE(decodeSubroutinePayload(*bytes));
    CHECK(decodeSubroutinePayload(*bytes, std::span(&builtin, 1)));
    value.body = value.overrides;
    CHECK_FALSE(encodeSubroutinePayload(value, std::span(&builtin, 1)));
    value = valid;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Package);
    CHECK_FALSE(encodeSubroutinePayload(value));

    DeclaredTypePayload declared;
    declared.parent = localReference(ObjectId{1});
    std::vector<OwnedRecord> records = {
        {RecordKind::Subroutine, 1, *encodeSubroutinePayload(valid)},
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

TEST_CASE("Subroutine byte restoration remaps typed graph edges and preserves cached states",
          "[slcu]") {
    struct Referents {
        FormalArgumentSymbol* argument;
        StatementBlockSymbol* block;
        VariableSymbol* variable;
        SubroutineSymbol* overrideTarget;
        MethodPrototypeSymbol* prototype;
    };
    auto makeReferents = [](Compilation& compilation) {
        return Referents{
            compilation.emplace<FormalArgumentSymbol>(
                "arg", SourceLocation{}, ArgumentDirection::Out, VariableLifetime::Automatic),
            compilation.emplace<StatementBlockSymbol>(compilation, "block", SourceLocation{},
                                                      StatementBlockKind::Sequential,
                                                      VariableLifetime::Automatic),
            compilation.emplace<VariableSymbol>("v", SourceLocation{}, VariableLifetime::Automatic),
            compilation.emplace<SubroutineSymbol>(compilation, "base", SourceLocation{},
                                                  VariableLifetime::Automatic,
                                                  SubroutineKind::Function),
            compilation.emplace<MethodPrototypeSymbol>(compilation, "proto", SourceLocation{},
                                                       SubroutineKind::Function, Visibility::Public,
                                                       MethodFlags::None)};
    };
    std::vector<std::vector<byte>> records;
    {
        Compilation producer;
        auto refs = makeReferents(producer);
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            return StringId{1};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("no syntax in cached fixture");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            if (&value == refs.argument)
                return localReference(ObjectId{3});
            if (&value == refs.block)
                return localReference(ObjectId{4});
            if (&value == refs.variable)
                return localReference(ObjectId{5});
            if (&value == refs.overrideTarget)
                return localReference(ObjectId{6});
            if (&value == refs.prototype)
                return localReference(ObjectId{7});
            FAIL("unexpected symbol");
            return Reference{};
        };
        auto type = [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
            return localReference(ObjectId{2});
        };
        auto statement = [](const Statement& body) -> nonstd::expected<Reference, std::string> {
            CHECK(&body == &InvalidStatement::Instance);
            return localReference(ObjectId{8});
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        for (unsigned cache = 0; cache < 3; cache++) {
            for (bool body : {false, true}) {
                SubroutineSnapshot state;
                state.common.kind = SymbolKind::Subroutine;
                state.common.name = "f";
                state.defaultLifetime = VariableLifetime::Automatic;
                state.subroutineKind = SubroutineKind::Task;
                state.visibility = Visibility::Local;
                state.flags = MethodFlags((1u << 17) - 1);
                state.outOfBlockIndex = UINT32_MAX;
                state.arguments = {refs.argument, refs.argument};
                state.blocks = {refs.block};
                state.returnVariable = state.thisVariable = refs.variable;
                state.overrides = refs.overrideTarget;
                state.prototype = refs.prototype;
                if (cache)
                    state.hasOutputArguments = cache == 2;
                if (body)
                    state.body = &InvalidStatement::Instance;
                auto native = SubroutineSnapshotAccess::restore(producer, state);
                REQUIRE(native);
                auto payload = captureSubroutine(producer, **native, context, type, statement);
                REQUIRE(payload);
                records.push_back(*encodeSubroutinePayload(*payload));
                CHECK_FALSE(captureSubroutine(producer, **native, context, type, statement, {}, 2));
                CHECK_FALSE(
                    captureSubroutine(producer, **native, context, type, statement, {}, 3, 0));
                auto missingType =
                    [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
                    return Reference{};
                };
                CHECK_FALSE(captureSubroutine(producer, **native, context, missingType, statement));
            }
        }
    }
    Compilation destination;
    auto refs = makeReferents(destination);
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> { return "f"sv; };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        switch (ref.value) {
            case 3:
                return refs.argument;
            case 4:
                return refs.block;
            case 5:
                return refs.variable;
            case 6:
                return refs.overrideTarget;
            case 7:
                return refs.prototype;
            default:
                return nullptr;
        }
    };
    auto statement = [](const Reference& ref) -> const Statement* {
        return ref == localReference(ObjectId{8}) ? &InvalidStatement::Instance : nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    for (size_t i = 0; i < records.size(); i++) {
        auto payload = decodeSubroutinePayload(records[i]);
        REQUIRE(payload);
        auto state = decodeSubroutineSnapshot(*payload, context, statement, {}, 3);
        REQUIRE(state);
        CHECK(state->arguments ==
              std::vector<const FormalArgumentSymbol*>{refs.argument, refs.argument});
        CHECK(state->blocks == std::vector<const StatementBlockSymbol*>{refs.block});
        CHECK(state->returnVariable == refs.variable);
        CHECK(state->thisVariable == refs.variable);
        CHECK(state->overrides == refs.overrideTarget);
        CHECK(state->prototype == refs.prototype);
        CHECK(state->flags.bits() == ((1u << 17) - 1));
        CHECK(state->outOfBlockIndex == UINT32_MAX);
        CHECK(state->defaultLifetime == VariableLifetime::Automatic);
        CHECK(state->subroutineKind == SubroutineKind::Task);
        CHECK(state->visibility == Visibility::Local);
        CHECK(state->hasOutputArguments.has_value() == (i >= 2));
        CHECK(bool(state->body) == (i % 2 != 0));
        auto native = SubroutineSnapshotAccess::restore(destination, *state);
        REQUIRE(native);
        if (i >= 2)
            CHECK((*native)->hasOutputArgs() == (i >= 4));
        if (i % 2)
            CHECK(&(*native)->getBody() == &InvalidStatement::Instance);
        CHECK_FALSE(decodeSubroutineSnapshot(*payload, context, statement, {}, 2));
        for (auto field : {&payload->returnVariable, &payload->thisVariable, &payload->overrides,
                           &payload->prototype, &payload->arguments[0], &payload->blocks[0]}) {
            auto original = *field;
            *field = localReference(ObjectId{99});
            CHECK_FALSE(decodeSubroutineSnapshot(*payload, context, statement));
            *field = localReference(ObjectId{
                field == &payload->returnVariable || field == &payload->thisVariable ? 6u : 5u});
            CHECK_FALSE(decodeSubroutineSnapshot(*payload, context, statement));
            *field = original;
        }
        payload->body = localReference(ObjectId{99});
        CHECK_FALSE(decodeSubroutineSnapshot(*payload, context, statement));
    }
}
