// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ClassTypeCodec.h"
#include "../../../source/serialization/ClassTypeGraph.h"
#include "../../../source/serialization/RecordWriter.h"
#include "SlcuRecordKind.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/Expression.h"
#include "slang/ast/symbols/SubroutineSymbols.h"
#include "slang/ast/types/AllTypes.h"

using namespace slang::serialization::detail;

TEST_CASE("Class records validate explicit cache presence framing and bounded edges", "[slcu]") {
    CHECK(isScopeRecordKind(RecordKind::ClassType));
    ClassTypePayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::ClassType);
    value.common.name = StringId{1};
    value.common.attributes = {localReference(ObjectId{9})};
    value.canonical = localReference(ObjectId{UINT64_MAX});
    value.genericParameters = {localReference(ObjectId{3}), localReference(ObjectId{3})};
    value.implementsIfaces = {localReference(ObjectId{4})};
    value.declaredIfaces = value.implementsIfaces;
    value.specializationDepth = value.headerIndex = UINT32_MAX;
    for (unsigned cache = 0; cache < 3; cache++) {
        value.flags = cache == 0 ? 15 : cache == 1 ? 127 : 255;
        value.cachedBitstreamWidth = cache == 2 ? UINT64_MAX : 0;
        value.baseConstructorCall = cache == 2 ? localReference(ObjectId{5}) : Reference{};
        auto bytes = encodeClassTypePayload(value);
        REQUIRE(bytes);
        auto decoded = decodeClassTypePayload(*bytes, {}, 5);
        REQUIRE(decoded);
        CHECK(decoded->common == value.common);
        CHECK(decoded->canonical == value.canonical);
        CHECK(decoded->flags == value.flags);
        CHECK(decoded->cachedBitstreamWidth == value.cachedBitstreamWidth);
        CHECK(decoded->baseConstructorCall == value.baseConstructorCall);
        CHECK(decoded->specializationDepth == UINT32_MAX);
        CHECK(decoded->headerIndex == UINT32_MAX);
        CHECK(decoded->genericParameters == value.genericParameters);
        CHECK(decoded->implementsIfaces == value.implementsIfaces);
        CHECK(decoded->declaredIfaces == value.declaredIfaces);
        CHECK_FALSE(decodeClassTypePayload(*bytes, {}, 4));
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateClassTypePayload(std::span(*bytes).first(size)));
        auto bad = *bytes;
        auto reserved = 8 + encodeSymbolPayload(value.common)->size() + 7 * 16 + 12;
        bad[reserved] = byte{1};
        CHECK_FALSE(validateClassTypePayload(bad));
        bytes->push_back(byte{0});
        CHECK_FALSE(validateClassTypePayload(*bytes));
    }
    auto valid = value;
    for (uint32_t flags : {256u, 128u, 32u, 16u}) {
        value.flags = flags;
        CHECK_FALSE(encodeClassTypePayload(value));
    }
    value = valid;
    value.canonical = {};
    CHECK_FALSE(encodeClassTypePayload(value));
    value = valid;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TypeAlias);
    CHECK_FALSE(encodeClassTypePayload(value));
    value = valid;
    value.genericParameters[0] = {};
    CHECK_FALSE(encodeClassTypePayload(value));
    value = valid;
    const BuiltinReference builtin{RecordDomain::Object, 99};
    value.baseClass = {ReferenceTag::Builtin, RecordDomain::Object, 99};
    auto bytes = encodeClassTypePayload(value, std::span(&builtin, 1));
    REQUIRE(bytes);
    CHECK(validateClassTypePayload(*bytes));
    CHECK_FALSE(decodeClassTypePayload(*bytes));
    CHECK(decodeClassTypePayload(*bytes, std::span(&builtin, 1)));
    value.firstForward = value.baseClass;
    CHECK_FALSE(encodeClassTypePayload(value, std::span(&builtin, 1)));
    value = valid;
    value.canonical = {ReferenceTag::External, RecordDomain::Object, 1};
    CHECK_FALSE(encodeClassTypePayload(value));
}

TEST_CASE("Class byte restore resolves receiving identities and preserves raw caches", "[slcu]") {
    struct Referents {
        ClassType* type;
        ClassType* base;
        ClassType* iface;
        GenericClassDefSymbol* generic;
        VariableSymbol* thisVar;
        SubroutineSymbol* constructor;
        ForwardingTypedefSymbol* forward;
    };
    auto allocate = [](Compilation& compilation) {
        auto iface = compilation.emplace<ClassType>(compilation, "I", SourceLocation{});
        iface->isInterface = true;
        return Referents{compilation.emplace<ClassType>(compilation, "", SourceLocation{}),
                         compilation.emplace<ClassType>(compilation, "B", SourceLocation{}),
                         iface,
                         compilation.allocGenericClass("G", SourceLocation{}),
                         compilation.emplace<VariableSymbol>("this", SourceLocation{},
                                                             VariableLifetime::Automatic),
                         compilation.emplace<SubroutineSymbol>(compilation, "new", SourceLocation{},
                                                               VariableLifetime::Automatic,
                                                               SubroutineKind::Function),
                         compilation.emplace<ForwardingTypedefSymbol>(
                             "C", SourceLocation{}, ForwardTypeRestriction::Class)};
    };
    for (unsigned cache = 0; cache < 3; cache++) {
        std::vector<byte> bytes;
        {
            Compilation producer;
            auto refs = allocate(producer);
            ClassTypeSnapshot state;
            state.type.common.kind = SymbolKind::ClassType;
            state.type.common.name = "C";
            state.type.canonical = refs.type;
            state.genericClass = refs.generic;
            state.genericParameters = {refs.thisVar, refs.thisVar};
            state.thisVar = refs.thisVar;
            state.baseClass = refs.base;
            state.baseConstructor = refs.constructor;
            state.firstForward = refs.forward;
            state.implementsIfaces = {refs.iface, refs.iface};
            state.declaredIfaces = {refs.iface};
            state.isAbstract = state.isFinal = state.isUninstantiated = true;
            state.headerIndex = 5;
            state.specializationDepth = 3;
            if (cache) {
                state.baseConstructorCall = cache == 1 ? nullptr : &InvalidExpression::Instance;
                state.cachedBitstreamWidth = cache == 1 ? 0 : UINT64_MAX;
                state.cachedHasCycles = cache == 2;
            }
            REQUIRE(ClassTypeSnapshotAccess::restore(producer, *refs.type, state));
            auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
                return StringId{1};
            };
            auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
                return LocationId{};
            };
            auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
                FAIL("unexpected syntax");
                return SyntaxId{};
            };
            const Symbol* symbols[] = {refs.type,    refs.base,        refs.iface,  refs.generic,
                                       refs.thisVar, refs.constructor, refs.forward};
            auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
                for (size_t i = 0; i < std::size(symbols); i++)
                    if (symbols[i] == &value)
                        return localReference(ObjectId{i + 1});
                return nonstd::make_unexpected("missing symbol"s);
            };
            auto expression =
                [](const Expression& value) -> nonstd::expected<Reference, std::string> {
                REQUIRE(&value == &InvalidExpression::Instance);
                return localReference(ObjectId{8});
            };
            SymbolCaptureContext context{string, location, syntax, symbol};
            auto payload = captureClassType(producer, *refs.type, context, expression, {}, 5);
            REQUIRE(payload);
            bytes = *encodeClassTypePayload(*payload);
            CHECK_FALSE(captureClassType(producer, *refs.type, context, expression, {}, 4));
        }
        Compilation destination;
        auto refs = allocate(destination);
        const Symbol* symbols[] = {refs.type,    refs.base,        refs.iface,  refs.generic,
                                   refs.thisVar, refs.constructor, refs.forward};
        auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
            return "C"sv;
        };
        auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
            return SourceLocation{};
        };
        auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
        auto symbol = [&](const Reference& ref) -> const Symbol* {
            return ref.tag == ReferenceTag::Local && ref.value && ref.value <= std::size(symbols)
                       ? symbols[ref.value - 1]
                       : nullptr;
        };
        auto expression = [](const Reference& ref) -> const Expression* {
            return ref == localReference(ObjectId{8}) ? &InvalidExpression::Instance : nullptr;
        };
        SymbolRestoreContext context{string, location, syntax, symbol};
        auto payload = decodeClassTypePayload(bytes);
        REQUIRE(payload);
        auto state = decodeClassTypeSnapshot(*payload, context, expression, {}, 5);
        REQUIRE(state);
        REQUIRE(ClassTypeSnapshotAccess::restore(destination, *refs.type, *state));
        auto captured = ClassTypeSnapshotAccess::capture(destination, *refs.type);
        REQUIRE(captured);
        CHECK(captured->type.canonical == refs.type);
        CHECK(captured->type.common.name == "C");
        CHECK(captured->genericClass == refs.generic);
        CHECK(captured->thisVar == refs.thisVar);
        CHECK(captured->baseClass == refs.base);
        CHECK(captured->baseConstructor == refs.constructor);
        CHECK(captured->firstForward == refs.forward);
        CHECK(captured->genericParameters ==
              std::vector<const Symbol*>{refs.thisVar, refs.thisVar});
        CHECK(captured->implementsIfaces == std::vector<const Type*>{refs.iface, refs.iface});
        CHECK(captured->declaredIfaces == std::vector<const Type*>{refs.iface});
        CHECK(captured->baseConstructorCall.has_value() == (cache != 0));
        CHECK(captured->cachedBitstreamWidth.has_value() == (cache != 0));
        CHECK(captured->cachedHasCycles.has_value() == (cache != 0));
        CHECK(captured->headerIndex == 5);
        CHECK(captured->specializationDepth == 3);
        if (cache) {
            CHECK(refs.type->getBaseConstructorCall() ==
                  (cache == 1 ? nullptr : &InvalidExpression::Instance));
            CHECK(refs.type->getBitstreamWidth() == (cache == 1 ? 0 : UINT64_MAX));
            CHECK(refs.type->hasCycles() == (cache == 2));
        }
        CHECK_FALSE(decodeClassTypeSnapshot(*payload, context, expression, {}, 4));
        for (auto field : {&payload->canonical, &payload->genericClass, &payload->thisVar,
                           &payload->baseClass, &payload->baseConstructor, &payload->firstForward,
                           &payload->implementsIfaces[0], &payload->declaredIfaces[0]}) {
            auto saved = *field;
            *field = localReference(ObjectId{99});
            CHECK_FALSE(decodeClassTypeSnapshot(*payload, context, expression));
            *field = localReference(ObjectId{field == &payload->thisVar ? 1u : 5u});
            CHECK_FALSE(decodeClassTypeSnapshot(*payload, context, expression));
            *field = saved;
        }
    }
}

TEST_CASE("Class graph validation distinguishes inheritance from ordinary reference cycles",
          "[slcu]") {
    auto make = [](uint64_t id) {
        ClassTypePayload value;
        value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::ClassType);
        value.common.name = StringId{1};
        value.canonical = localReference(ObjectId{id});
        return value;
    };
    std::vector<std::pair<uint64_t, ClassTypePayload>> records;
    auto validate = [&](uint64_t nodes = 100, uint64_t entries = 100, uint64_t depth = 100) {
        std::vector<std::vector<byte>> payloads;
        std::vector<RecordInput> inputs;
        for (auto& [id, value] : records) {
            auto bytes = encodeClassTypePayload(value);
            REQUIRE(bytes);
            payloads.push_back(std::move(*bytes));
        }
        for (size_t i = 0; i < records.size(); i++)
            inputs.push_back({RecordKind::ClassType, records[i].first, payloads[i]});
        auto bytes = writeRecordTables(inputs, {});
        REQUIRE(bytes);
        auto view = RecordTableView::read(*bytes);
        REQUIRE(view);
        return validateClassTypeLinks(*view, {}, nodes, entries, depth);
    };
    records = {{UINT64_MAX, make(UINT64_MAX)}, {3, make(3)}, {7, make(7)}};
    records[1].second.baseClass = localReference(ObjectId{UINT64_MAX});
    records[2].second.baseClass = localReference(ObjectId{3});
    records[2].second.implementsIfaces = {localReference(ObjectId{UINT64_MAX}),
                                          localReference(ObjectId{UINT64_MAX})};
    CHECK(validate(3, 2, 3));
    CHECK_FALSE(validate(2, 2, 3));
    CHECK_FALSE(validate(3, 1, 3));
    CHECK_FALSE(validate(3, 2, 2));
    records[0].second.canonical = localReference(ObjectId{3});
    CHECK_FALSE(validate());
    records[0].second.canonical = localReference(ObjectId{UINT64_MAX});
    records[0].second.baseClass = localReference(ObjectId{7});
    CHECK_FALSE(validate());
    records[0].second.baseClass = {};
    records[0].second.declaredIfaces = {localReference(ObjectId{7})};
    CHECK_FALSE(validate());
    records[0].second.declaredIfaces.clear();
    records[0].second.baseClass = localReference(ObjectId{99});
    CHECK_FALSE(validate());
    records[0].second.baseClass = {};
    // These are not inheritance edges and must not enter this cycle pass.
    records[0].second.genericParameters = {localReference(ObjectId{7})};
    records[2].second.genericParameters = {localReference(ObjectId{UINT64_MAX})};
    CHECK(validate());
    records.clear();
    for (uint64_t id = 1; id <= 4096; id++) {
        auto value = make(id);
        if (id > 1)
            value.baseClass = localReference(ObjectId{id - 1});
        records.emplace_back(id, std::move(value));
    }
    CHECK(validate(4096, 0, 4096));
    CHECK_FALSE(validate(4096, 0, 4095));
    std::reverse(records.begin(), records.end());
    CHECK(validate(4096, 0, 4096));
    CHECK_FALSE(validate(4096, 0, 4095));
}
