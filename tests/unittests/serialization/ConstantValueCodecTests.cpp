// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ConstantValueCodec.h"
#include "Test.h"
#include <bit>

using namespace slang::serialization::detail;

namespace {
struct ValueStore {
    std::vector<std::string> strings;
    std::vector<const ConstantValue*> pending;
    std::vector<OwnedRecord> records;
    std::vector<ConstantValue> restored;

    void capture(const ConstantValue& root) {
        pending.push_back(&root);
        auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(text);
            return StringId{strings.size()};
        };
        auto child = [&](const ConstantValue& value) -> nonstd::expected<ValueId, std::string> {
            pending.push_back(&value);
            return ValueId{pending.size()};
        };
        for (size_t i = 0; i < pending.size(); i++) {
            auto record = encodeConstantValue(*pending[i], ValueId{i + 1}, string, child);
            REQUIRE(record);
            records.push_back(std::move(*record));
        }
        pending.clear();
    }

    void restore() {
        auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
            REQUIRE((id.value && id.value <= strings.size()));
            return strings[size_t(id.value - 1)];
        };
        auto child = [&](ValueId id) -> nonstd::expected<ConstantValue, std::string> {
            REQUIRE((id.value && id.value <= restored.size()));
            return restored[size_t(id.value - 1)];
        };
        restored.resize(records.size());
        for (size_t i = records.size(); i-- > 0;) {
            auto& record = records[i];
            auto value = decodeConstantValue(record.kind, record.payload, string, child);
            REQUIRE(value);
            restored[i] = std::move(*value);
        }
        records.clear();
        strings.clear();
    }
};
} // namespace

TEST_CASE("SLCU constants preserve every native variant and aggregate metadata", "[slcu]") {
    ValueStore store;
    {
        ConstantValue::Elements elements;
        elements.emplace_back();
        elements.emplace_back(SVInt::fromString("129'sh1xz0123456789abcdef0123456789"));
        elements.emplace_back(real_t(std::bit_cast<double>(uint64_t(0x8000000000000000))));
        elements.emplace_back(shortreal_t(std::bit_cast<float>(uint32_t(0xffc12345))));
        elements.emplace_back(ConstantValue::NullPlaceholder{});
        elements.emplace_back(ConstantValue::Elements{});
        elements.emplace_back(std::string("a\0b", 3));
        AssociativeArray map;
        map.defaultValue = ConstantValue(std::string("fallback"));
        map.emplace(ConstantValue(std::string("a")), ConstantValue(SVInt(32, 7, false)));
        map.emplace(ConstantValue(std::string("b")), ConstantValue(ConstantValue::Elements{}));
        elements.emplace_back(std::move(map));
        SVQueue queue;
        queue.maxBound = UINT32_MAX;
        queue.emplace_back(SVInt(32, 42, true));
        elements.emplace_back(std::move(queue));
        SVUnion unionVal;
        unionVal.activeMember = 0;
        unionVal.value = ConstantValue(real_t(1.25));
        elements.emplace_back(std::move(unionVal));
        elements.emplace_back(ConstantValue::UnboundedPlaceholder{});
        SVUnion inactive;
        inactive.value = ConstantValue(ConstantValue::NullPlaceholder{});
        elements.emplace_back(std::move(inactive));
        elements.emplace_back(real_t(std::bit_cast<double>(uint64_t(0x7ff812345678abcd))));
        elements.emplace_back(shortreal_t(std::bit_cast<float>(uint32_t(0x80000000))));
        ConstantValue root(std::move(elements));
        store.capture(root);
    }
    store.restore();
    REQUIRE(store.restored.front().isUnpacked());
    auto values = store.restored.front().elements();
    REQUIRE(values.size() == 14);
    CHECK(values[0].bad());
    CHECK(values[1].integer().getBitWidth() == 129);
    CHECK(values[1].integer().isSigned());
    CHECK(values[1].integer().hasUnknown());
    CHECK(exactlyEqual(values[1].integer(),
                       SVInt::fromString("129'sh1xz0123456789abcdef0123456789")));
    CHECK(std::bit_cast<uint64_t>(values[2].real().v) == 0x8000000000000000);
    CHECK(std::bit_cast<uint32_t>(values[3].shortReal().v) == 0xffc12345);
    CHECK(values[4].isNullHandle());
    CHECK(values[5].isUnpacked());
    CHECK(values[5].elements().empty());
    CHECK(values[6].str() == std::string("a\0b", 3));
    REQUIRE(values[7].isMap());
    CHECK(values[7].map()->defaultValue.str() == "fallback");
    REQUIRE(values[7].map()->size() == 2);
    CHECK(values[7].map()->begin()->first.str() == "a");
    CHECK(values[7].map()->begin()->second.integer() == SVInt(32, 7, false));
    CHECK(values[7].map()->rbegin()->second.elements().empty());
    REQUIRE(values[8].isQueue());
    CHECK(values[8].queue()->maxBound == UINT32_MAX);
    REQUIRE(values[8].queue()->size() == 1);
    CHECK(values[8].queue()->front().integer() == SVInt(32, 42, true));
    REQUIRE(values[9].isUnion());
    REQUIRE(values[9].unionVal()->activeMember);
    CHECK(*values[9].unionVal()->activeMember == 0);
    CHECK(values[9].unionVal()->value.real().v == 1.25);
    CHECK(values[10].isUnbounded());
    CHECK_FALSE(values[11].unionVal()->activeMember);
    CHECK(values[11].unionVal()->value.isNullHandle());
    CHECK(std::bit_cast<uint64_t>(values[12].real().v) == 0x7ff812345678abcd);
    CHECK(std::bit_cast<uint32_t>(values[13].shortReal().v) == 0x80000000);
}

TEST_CASE("SLCU constant payload validates tags shapes inactive fields and limits", "[slcu]") {
    ConstantPayload value;
    value.kind = ConstantKind::Map;
    value.children = {ValueId{1}, ValueId{UINT64_MAX}, ValueId{7}};
    auto bytes = encodeConstantPayload(value);
    REQUIRE(bytes);
    REQUIRE(bytes->size() == 56);
    CHECK((*bytes)[0] == byte(8));
    CHECK((*bytes)[24] == byte(3));
    auto decoded = decodeConstantPayload(*bytes);
    REQUIRE(decoded);
    CHECK(decoded->children == value.children);
    for (size_t i = 0; i < bytes->size(); i++)
        CHECK_FALSE(validateConstantPayload(std::span(*bytes).first(i)));
    CHECK_FALSE(decodeConstantPayload(*bytes, 2));
    for (size_t offset : {size_t(0), size_t(1), size_t(2), size_t(8), size_t(16), size_t(24)}) {
        auto corrupt = *bytes;
        corrupt[offset] = byte(255);
        CHECK_FALSE(validateConstantPayload(corrupt));
    }
    auto corrupt = *bytes;
    corrupt[32] = byte(0);
    CHECK_FALSE(validateConstantPayload(corrupt));
    corrupt = *bytes;
    corrupt.push_back(byte(0));
    CHECK_FALSE(validateConstantPayload(corrupt));
    value.children.pop_back();
    CHECK_FALSE(encodeConstantPayload(value));
    value = {};
    value.kind = ConstantKind::ShortReal;
    value.bits = uint64_t(1) << 32;
    CHECK_FALSE(encodeConstantPayload(value));
    value = {};
    value.kind = ConstantKind::Union;
    value.children = {ValueId{1}};
    value.bits = 1;
    CHECK_FALSE(encodeConstantPayload(value));
    value.hasActiveMember = true;
    CHECK(encodeConstantPayload(value));
    value = {};
    value.kind = ConstantKind::String;
    CHECK_FALSE(encodeConstantPayload(value));
}

TEST_CASE("SLCU constants reject absent storage unresolved links and duplicate map keys",
          "[slcu]") {
    size_t calls = 0;
    auto string = [&](std::string_view) -> nonstd::expected<StringId, std::string> {
        calls++;
        return StringId{1};
    };
    auto child = [&](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
        calls++;
        return ValueId{1};
    };
    ConstantValue absentMap(ConstantValue::Map{});
    ConstantValue absentQueue(ConstantValue::Queue{});
    ConstantValue absentUnion(ConstantValue::Union{});
    for (auto ptr : {&absentMap, &absentQueue, &absentUnion})
        CHECK_FALSE(encodeConstantValue(*ptr, ValueId{1}, string, child));
    CHECK(calls == 0);
    ConstantPayload map;
    map.kind = ConstantKind::Map;
    map.children = {ValueId{1}, ValueId{2}, ValueId{3}, ValueId{2}, ValueId{4}};
    auto bytes = encodeConstantPayload(map);
    REQUIRE(bytes);
    auto restoreString = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        return "text"sv;
    };
    auto duplicateKey = [](ValueId id) -> nonstd::expected<ConstantValue, std::string> {
        return ConstantValue(SVInt(32, id.value, false));
    };
    CHECK_FALSE(
        decodeConstantValue(RecordKind::ConstantValue, *bytes, restoreString, duplicateKey));
    auto missing = [](ValueId) -> nonstd::expected<ConstantValue, std::string> {
        return nonstd::make_unexpected("missing value"s);
    };
    CHECK_FALSE(decodeConstantValue(RecordKind::ConstantValue, *bytes, restoreString, missing));
    CHECK_FALSE(decodeConstantValue(RecordKind::StringBytes, *bytes, restoreString, missing));
    ConstantPayload str;
    str.kind = ConstantKind::String;
    str.string = StringId{UINT64_MAX};
    bytes = encodeConstantPayload(str);
    REQUIRE(bytes);
    CHECK_FALSE(
        decodeConstantValue(RecordKind::ConstantValue, *bytes, restoreString, missing, 1, 3));
}

TEST_CASE("SLCU associative maps restore ordered union keys", "[slcu]") {
    ValueStore store;
    {
        auto key = [](uint32_t member, uint64_t value) {
            SVUnion result;
            result.activeMember = member;
            result.value = ConstantValue(SVInt(32, value, false));
            return ConstantValue(std::move(result));
        };
        auto first = key(0, 1);
        auto second = key(0, 2);
        auto third = key(1, 0);
        CHECK(first < second);
        CHECK(second < third);
        CHECK((first <=> first) == std::partial_ordering::equivalent);
        AssociativeArray map;
        map.emplace(std::move(third), ConstantValue(std::string("third")));
        map.emplace(std::move(first), ConstantValue(std::string("first")));
        map.emplace(std::move(second), ConstantValue(std::string("second")));
        ConstantValue value(std::move(map));
        store.capture(value);
    }
    store.restore();
    auto& map = *store.restored.front().map();
    REQUIRE(map.size() == 3);
    CHECK(map.begin()->second.str() == "first");
    CHECK(std::next(map.begin())->second.str() == "second");
    CHECK(map.rbegin()->second.str() == "third");
    CHECK(map.defaultValue.bad());
}
