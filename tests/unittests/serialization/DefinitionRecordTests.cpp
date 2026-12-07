// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DefinitionRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

namespace {
DefinitionPayload definitionState() {
    DefinitionPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Definition);
    value.common.name = StringId{1};
    value.parent = {ReferenceTag::Local, RecordDomain::Object, 1};
    value.defaultNetType = {ReferenceTag::Local, RecordDomain::Object, 2};
    value.library = {ReferenceTag::Local, RecordDomain::Library, 1};
    value.kind = *WireEnum<DefinitionKind>::encode(DefinitionKind::Module);
    value.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Static);
    value.unconnectedDrive = *WireEnum<UnconnectedDrive>::encode(UnconnectedDrive::None);
    return value;
}
} // namespace

TEST_CASE("Definition records retain declaration and binding state", "[slcu]") {
    auto value = definitionState();
    auto bytes = encodeDefinitionPayload(value);
    REQUIRE(bytes);
    CHECK(bytes->size() == 192);
    auto decoded = decodeDefinitionPayload(*bytes, {}, 0);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    value.index = UINT32_MAX;
    value.cellDefine = true;
    value.hasNonAnsiPorts = true;
    value.timeScale = TimeScale{{TimeUnit::Nanoseconds, TimeScaleMagnitude::Ten},
                                {TimeUnit::Picoseconds, TimeScaleMagnitude::One}};
    value.portList = SyntaxId{9};
    value.externHeader = SyntaxId{10};
    value.syntaxTree = {ReferenceTag::Local, RecordDomain::Object, 3};
    ParameterPayload parameter;
    parameter.name = StringId{2};
    parameter.syntax = SyntaxId{11};
    parameter.declaration = SyntaxId{12};
    parameter.attributes = {SyntaxId{13}};
    value.parameters.push_back(parameter);
    value.modports = {StringId{3}, StringId{4}};
    BindPayload bind;
    bind.syntax = SyntaxId{14};
    bind.configRule = SyntaxId{15};
    bind.configBlock = SyntaxId{16};
    bind.instantiationDefinition = SyntaxId{17};
    bind.isNewConfigRoot = true;
    bind.libraries = {{ReferenceTag::External, RecordDomain::Library, UINT64_MAX}};
    value.binds.push_back(bind);
    bytes = encodeDefinitionPayload(value);
    REQUIRE(bytes);
    decoded = decodeDefinitionPayload(*bytes, {}, 6);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    CHECK_FALSE(decodeDefinitionPayload(*bytes, {}, 5));
    for (auto kind : {DefinitionKind::Module, DefinitionKind::Interface, DefinitionKind::Program}) {
        value.kind = *WireEnum<DefinitionKind>::encode(kind);
        for (auto lifetime : {VariableLifetime::Automatic, VariableLifetime::Static}) {
            value.lifetime = *WireEnum<VariableLifetime>::encode(lifetime);
            for (auto drive :
                 {UnconnectedDrive::None, UnconnectedDrive::Pull0, UnconnectedDrive::Pull1}) {
                value.unconnectedDrive = *WireEnum<UnconnectedDrive>::encode(drive);
                bytes = encodeDefinitionPayload(value);
                REQUIRE(bytes);
                decoded = decodeDefinitionPayload(*bytes);
                REQUIRE(decoded);
                CHECK(*decoded == value);
            }
        }
    }
    value.defaultNetType = {ReferenceTag::Builtin, RecordDomain::Object, 7};
    BuiltinReference builtins[] = {{RecordDomain::Object, 7}};
    CHECK_FALSE(encodeDefinitionPayload(value));
    bytes = encodeDefinitionPayload(value, builtins);
    REQUIRE(bytes);
    CHECK(validateDefinitionPayload(*bytes));
    CHECK_FALSE(decodeDefinitionPayload(*bytes));
    REQUIRE(decodeDefinitionPayload(*bytes, builtins));
}

TEST_CASE("Definition framing rejects truncated state inactive fields and invalid enums",
          "[slcu]") {
    auto value = definitionState();
    BindPayload bind;
    bind.syntax = SyntaxId{1};
    bind.libraries = {{ReferenceTag::Local, RecordDomain::Library, 1}};
    value.binds.push_back(bind);
    auto bytes = encodeDefinitionPayload(value);
    REQUIRE(bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateDefinitionPayload(std::span(*bytes).first(size)));
    for (size_t offset :
         {size_t(0),   size_t(8),   size_t(12),  size_t(48),  size_t(49),  size_t(50),  size_t(64),
          size_t(80),  size_t(96),  size_t(116), size_t(120), size_t(124), size_t(128), size_t(132),
          size_t(136), size_t(140), size_t(144), size_t(148), size_t(168), size_t(176), size_t(184),
          size_t(224), size_t(225), size_t(232), size_t(240)}) {
        auto invalid = *bytes;
        invalid[offset] = byte{0xff};
        CHECK_FALSE(validateDefinitionPayload(invalid));
    }
    bytes->push_back(byte{0});
    CHECK_FALSE(validateDefinitionPayload(*bytes));
    value.binds[0].syntax = {};
    CHECK_FALSE(encodeDefinitionPayload(value));
    value = definitionState();
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::CompilationUnit);
    CHECK_FALSE(encodeDefinitionPayload(value));
    value = definitionState();
    value.modports = {StringId{}};
    CHECK_FALSE(encodeDefinitionPayload(value));
}

TEST_CASE("Definition records use semantic identity indexes", "[slcu]") {
    auto value = definitionState();
    auto bytes = encodeDefinitionPayload(value);
    REQUIRE(bytes);
    RecordInput input{RecordKind::Definition, UINT64_MAX, *bytes};
    auto image = writeRecordTables(std::span(&input, 1), {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    auto index = view->find(RecordDomain::Object, UINT64_MAX);
    REQUIRE(index);
    CHECK(view->getRecords()[*index].section == 7);
    auto decoded = decodeDefinitionPayload(view->getPayload(*index));
    REQUIRE(decoded);
    CHECK(*decoded == value);
}
