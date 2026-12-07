// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

namespace {
CompilationUnitPayload unitState() {
    CompilationUnitPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::CompilationUnit);
    value.common.name = StringId{1};
    value.library = {ReferenceTag::Local, RecordDomain::Library, 1};
    return value;
}
} // namespace

TEST_CASE("Compilation unit records preserve optional time declarations", "[slcu]") {
    auto value = unitState();
    auto bytes = encodeCompilationUnitPayload(value);
    REQUIRE(bytes);
    CHECK(bytes->size() == 120);
    auto decoded = decodeCompilationUnitPayload(*bytes);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    value.usesTimeScale = true;
    value.anyMembers = true;
    value.timeScale = TimeScale{{TimeUnit::Nanoseconds, TimeScaleMagnitude::Ten},
                                {TimeUnit::Picoseconds, TimeScaleMagnitude::One}};
    value.unitsRange = CompilationUnitPayload::Range{};
    value.precisionRange = {{LocationId{UINT64_MAX}, LocationId{7}}};
    bytes = encodeCompilationUnitPayload(value);
    REQUIRE(bytes);
    decoded = decodeCompilationUnitPayload(*bytes);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    value.library = {ReferenceTag::Builtin, RecordDomain::Library, 42};
    BuiltinReference builtins[] = {{RecordDomain::Library, 42}};
    CHECK_FALSE(encodeCompilationUnitPayload(value));
    bytes = encodeCompilationUnitPayload(value, builtins);
    REQUIRE(bytes);
    CHECK(validateCompilationUnitPayload(*bytes));
    CHECK_FALSE(decodeCompilationUnitPayload(*bytes));
    decoded = decodeCompilationUnitPayload(*bytes, builtins);
    REQUIRE(decoded);
    CHECK(*decoded == value);
}

TEST_CASE("Compilation unit records reject malformed and inactive fields", "[slcu]") {
    auto value = unitState();
    auto bytes = encodeCompilationUnitPayload(value);
    REQUIRE(bytes);
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateCompilationUnitPayload(std::span(*bytes).first(size)));
    for (size_t offset : {size_t(0), size_t(8), size_t(12), size_t(48), size_t(49), size_t(50),
                          size_t(64), size_t(68), size_t(72), size_t(76), size_t(80), size_t(84),
                          size_t(88), size_t(96), size_t(104), size_t(112)}) {
        auto invalid = *bytes;
        invalid[offset] = byte{0xff};
        CHECK_FALSE(validateCompilationUnitPayload(invalid));
        CHECK_FALSE(decodeCompilationUnitPayload(invalid));
    }
    bytes->push_back(byte{0});
    CHECK_FALSE(validateCompilationUnitPayload(*bytes));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Attribute);
    CHECK_FALSE(encodeCompilationUnitPayload(value));
    value = unitState();
    value.timeScale = TimeScale{{TimeUnit::Nanoseconds, TimeScaleMagnitude(3)},
                                {TimeUnit::Picoseconds, TimeScaleMagnitude::One}};
    CHECK_FALSE(encodeCompilationUnitPayload(value));
    value = unitState();
    value.common.attributes = {{ReferenceTag::Local, RecordDomain::Object, 2}};
    bytes = encodeCompilationUnitPayload(value);
    REQUIRE(bytes);
    CHECK_FALSE(decodeCompilationUnitPayload(*bytes, {}, 0));
    REQUIRE(decodeCompilationUnitPayload(*bytes, {}, 1));
}

TEST_CASE("Compilation units use semantic object identities in record tables", "[slcu]") {
    auto value = unitState();
    auto bytes = encodeCompilationUnitPayload(value);
    REQUIRE(bytes);
    RecordInput input{RecordKind::CompilationUnit, UINT64_MAX, *bytes};
    auto image = writeRecordTables(std::span(&input, 1), {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    auto index = view->find(RecordDomain::Object, UINT64_MAX);
    REQUIRE(index);
    CHECK(view->getRecords()[*index].section == 7);
    auto decoded = decodeCompilationUnitPayload(view->getPayload(*index));
    REQUIRE(decoded);
    CHECK(*decoded == value);
}
