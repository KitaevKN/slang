// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/RegistrationRecords.h"
#include "Test.h"

using namespace slang::serialization::detail;

namespace {
constexpr BuiltinReference codes[] = {{RecordDomain::Object, 1}, {RecordDomain::Object, 200}};

RegistrationPayload registration() {
    RegistrationPayload value;
    value.root.owner = {ReferenceTag::Builtin, RecordDomain::Object, 1};
    value.root.members = {{localReference(ObjectId{9}), 1}, {localReference(ObjectId{2}), 7}};
    value.units = {ObjectId{9}, ObjectId{2}};
    value.trees = {ObjectId{31}, ObjectId{11}};
    value.packages = {ObjectId{8}};
    value.libraries = {LibraryId{5}, LibraryId{6}};
    value.globalInstantiations = {StringId{4}, StringId{1}};
    value.metadata.push_back({SyntaxId{99},
                              localReference(ObjectId{11}),
                              {ReferenceTag::Builtin, RecordDomain::Object, 200},
                              TimeScale{{TimeUnit::Nanoseconds, TimeScaleMagnitude::Ten},
                                        {TimeUnit::Picoseconds, TimeScaleMagnitude::One}},
                              UnconnectedDrive::Pull0,
                              true});
    value.anyElemsWithTimescales = true;
    return value;
}
} // namespace

TEST_CASE("Compilation registration wire preserves ordered roots and metadata", "[slcu]") {
    auto value = registration();
    auto encoded = encodeRegistrationPayload(value, codes);
    REQUIRE(encoded);
    CHECK(validateRegistrationPayload(*encoded));
    auto decoded = decodeRegistrationPayload(*encoded, codes);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    CHECK_FALSE(decodeRegistrationPayload(*encoded));
    CHECK_FALSE(decodeRegistrationPayload(*encoded, codes, 1));
    CHECK_FALSE(decodeRegistrationPayload(*encoded, codes, 100, encoded->size() - 1));
    REQUIRE(decodeRegistrationPayload(*encoded, codes, 100, encoded->size()));
    // Two root membership edges plus ten outer entries share one budget.
    CHECK_FALSE(decodeRegistrationPayload(*encoded, codes, 11));
    CHECK(decodeRegistrationPayload(*encoded, codes, 12));

    for (auto drive : {UnconnectedDrive::None, UnconnectedDrive::Pull0, UnconnectedDrive::Pull1}) {
        value.metadata[0].unconnectedDrive = drive;
        value.metadata[0].timeScale.reset();
        value.metadata[0].cellDefine = false;
        value.metadata[0].tree = {};
        value.metadata[0].defaultNetType = {};
        value.anyElemsWithTimescales = false;
        auto bytes = encodeRegistrationPayload(value, codes);
        REQUIRE(bytes);
        auto state = decodeRegistrationPayload(*bytes, codes);
        REQUIRE(state);
        CHECK(*state == value);
    }
    std::array input{RecordInput{RecordKind::CompilationRegistration, 0, *encoded}};
    auto image = writeRecordTables(input, {});
    REQUIRE(image);
    CHECK(RecordTableView::read(*image));
    std::array duplicates{input[0], input[0]};
    CHECK_FALSE(writeRecordTables(duplicates, {}));
}

TEST_CASE("Compilation registration wire rejects malformed state and framing", "[slcu]") {
    auto value = registration();
    auto encoded = encodeRegistrationPayload(value, codes);
    REQUIRE(encoded);
    for (size_t size = 0; size < encoded->size(); size++)
        CHECK_FALSE(validateRegistrationPayload(std::span(*encoded).first(size)));
    auto trailing = *encoded;
    trailing.push_back(byte{0});
    CHECK_FALSE(validateRegistrationPayload(trailing));
    auto bad = value;
    bad.root.owner = localReference(ObjectId{1});
    CHECK_FALSE(encodeRegistrationPayload(bad, codes));
    bad = value;
    std::swap(bad.units[0], bad.units[1]);
    CHECK_FALSE(encodeRegistrationPayload(bad, codes));
    for (auto field : {&RegistrationPayload::units, &RegistrationPayload::trees,
                       &RegistrationPayload::packages}) {
        bad = value;
        (bad.*field).push_back((bad.*field).front());
        CHECK_FALSE(encodeRegistrationPayload(bad, codes));
    }
    bad = value;
    bad.metadata.push_back(bad.metadata[0]);
    CHECK_FALSE(encodeRegistrationPayload(bad, codes));
    bad = value;
    bad.metadata[0].tree = localReference(ObjectId{123});
    CHECK_FALSE(encodeRegistrationPayload(bad, codes));
    bad = value;
    bad.metadata[0].tree = externalReference<RecordDomain::Object>(ExternalReferenceId{1});
    CHECK_FALSE(encodeRegistrationPayload(bad, codes));
    bad = value;
    bad.globalInstantiations[0] = {};
    CHECK_FALSE(encodeRegistrationPayload(bad, codes));

    // The length and count fields are always checked before any reserve or copy.
    for (size_t i = 0; i < 8; i++)
        (*encoded)[i] = byte{0xff};
    CHECK_FALSE(validateRegistrationPayload(*encoded));
    CHECK_FALSE(decodeRegistrationPayload(*encoded, codes));
}
