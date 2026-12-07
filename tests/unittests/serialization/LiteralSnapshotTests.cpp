// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/LiteralCodec.h"
#include "../../../source/serialization/LiteralSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

namespace {
struct LiteralImage {
    std::vector<byte> bytes;
    std::vector<std::string> strings;
    std::vector<ConstantValue> values;
};

LiteralImage captureImage(Compilation& compilation, const Expression& expression) {
    LiteralImage image;
    auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
        image.strings.emplace_back(text);
        return StringId{image.strings.size()};
    };
    auto location = [](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
        CHECK(loc == SourceLocation{});
        return LocationId{};
    };
    auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
        FAIL("native literal fixture has no syntax");
        return SyntaxId{};
    };
    auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
        CHECK(&value == expression.type);
        return localReference(ObjectId{1});
    };
    auto value = [&](const ConstantValue& constant) -> nonstd::expected<ValueId, std::string> {
        image.values.push_back(constant);
        return ValueId{image.values.size()};
    };
    auto payload = captureLiteral(compilation, expression, {string, location, syntax, symbol},
                                  value);
    REQUIRE(payload);
    auto bytes = encodeLiteralPayload(*payload);
    REQUIRE(bytes);
    image.bytes = std::move(*bytes);
    return image;
}

nonstd::expected<LiteralSnapshot, std::string> restoreImage(Compilation& compilation,
                                                            const LiteralImage& image,
                                                            ExpressionKind kind, const Type& type,
                                                            uint64_t maxTextBytes = uint64_t(1)
                                                                                    << 30) {
    std::vector<const ConstantValue*> values;
    for (auto& value : image.values)
        values.push_back(compilation.allocConstant(ConstantValue(value)));
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (!id.value || id.value > image.strings.size())
            return nonstd::make_unexpected("missing test string"s);
        return image.strings[size_t(id.value - 1)];
    };
    auto location = [](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        CHECK(id == LocationId{});
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref == localReference(ObjectId{1}) ? &type : nullptr;
    };
    auto value = [&](ValueId id) -> const ConstantValue* {
        return id.value && id.value <= values.size() ? values[size_t(id.value - 1)] : nullptr;
    };
    auto payload = decodeLiteralPayload(image.bytes, kind);
    if (!payload)
        return nonstd::make_unexpected(payload.error());
    return decodeLiteralSnapshot(*payload, {string, location, syntax, symbol}, value, {}, 1'000'000,
                                 maxTextBytes);
}
} // namespace

TEST_CASE("String literal snapshots retain text and shared constant storage", "[slcu]") {
    bool empty = GENERATE(false, true);
    bool wire = GENERATE(false, true);
    LiteralImage image;
    LiteralSnapshot snapshot;
    std::optional<ConstantValue> integer;
    std::string expected = empty ? "" : std::string("a\0b", 3);
    std::string raw = empty ? "\"\"" : "\"a\\0b\"";
    auto textBytes = expected.size() + raw.size();
    auto width = empty ? 8u : 24u;
    {
        Compilation producer;
        const auto& value = *producer.allocConstant(SVInt(width, empty ? 0 : 0x610062, false));
        auto literal = producer.emplace<StringLiteral>(producer.getType(width, IntegralFlags{}),
                                                       expected, raw, value, SourceRange{});
        CHECK_FALSE(LiteralSnapshotAccess::capture(producer, *literal, textBytes - 1));
        auto captured = LiteralSnapshotAccess::capture(producer, *literal, textBytes);
        REQUIRE(captured);
        snapshot = std::move(*captured);
        auto& state = std::get<LiteralSnapshot::String>(snapshot.value);
        CHECK(state.integer == &literal->getIntValue());
        integer = *state.integer;
        if (wire)
            image = captureImage(producer, *literal);
    }
    Compilation destination;
    snapshot.common.type = &destination.getType(width, IntegralFlags{});
    if (wire) {
        CHECK_FALSE(restoreImage(destination, image, ExpressionKind::StringLiteral,
                                 *snapshot.common.type, textBytes - 1));
        auto decoded = restoreImage(destination, image, ExpressionKind::StringLiteral,
                                    *snapshot.common.type, textBytes);
        REQUIRE(decoded);
        snapshot = std::move(*decoded);
        auto wrong = image;
        wrong.values[0] = real_t{1.0};
        CHECK_FALSE(
            restoreImage(destination, wrong, ExpressionKind::StringLiteral, *snapshot.common.type));
    }
    auto& state = std::get<LiteralSnapshot::String>(snapshot.value);
    if (!wire)
        state.integer = destination.allocConstant(std::move(*integer));
    // Both saved value references may designate the same interned constant.
    snapshot.common.constant = state.integer;
    CHECK_FALSE(LiteralSnapshotAccess::restore(destination, snapshot, textBytes - 1));
    auto restored = LiteralSnapshotAccess::restore(destination, snapshot, textBytes);
    REQUIRE(restored);
    image = {};
    auto& literal = (*restored)->as<StringLiteral>();
    CHECK(&literal.getIntValue() == state.integer);
    CHECK(literal.getConstant() == state.integer);
    state.value.clear();
    state.value.shrink_to_fit();
    state.rawValue.clear();
    state.rawValue.shrink_to_fit();
    CHECK(literal.getValue() == expected);
    CHECK(literal.getRawValue() == raw);
    CHECK(literal.getIntValue().integer() == (empty ? 0 : 0x610062));
    state.integer = nullptr;
    CHECK_FALSE(LiteralSnapshotAccess::restore(destination, snapshot));
    state.integer = destination.allocConstant(real_t{1.5});
    CHECK_FALSE(LiteralSnapshotAccess::restore(destination, snapshot));
}

TEST_CASE("Literal snapshots retain native values after producer allocator release", "[slcu]") {
    bool wire = GENERATE(false, true);
    LiteralImage image;
    auto kind = GENERATE(ExpressionKind::IntegerLiteral, ExpressionKind::RealLiteral,
                         ExpressionKind::TimeLiteral, ExpressionKind::UnbasedUnsizedIntegerLiteral,
                         ExpressionKind::NullLiteral, ExpressionKind::UnboundedLiteral);
    auto bits = SVInt::fromString("131'h7xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
    auto real = std::bit_cast<double>(uint64_t{0x7ff8000000000042});
    TimeScale scale{{TimeUnit::Nanoseconds, TimeScaleMagnitude::One},
                    {TimeUnit::Picoseconds, TimeScaleMagnitude::Ten}};
    LiteralSnapshot snapshot;
    auto typeFor = [&](Compilation& compilation) -> const Type& {
        switch (kind) {
            case ExpressionKind::IntegerLiteral:
                return compilation.getType(131, IntegralFlags::FourState);
            case ExpressionKind::RealLiteral:
            case ExpressionKind::TimeLiteral:
                return compilation.getRealType();
            case ExpressionKind::UnbasedUnsizedIntegerLiteral:
                return compilation.getIntType();
            case ExpressionKind::NullLiteral:
                return compilation.getNullType();
            default:
                return compilation.getUnboundedType();
        }
    };
    {
        Compilation producer;
        auto& type = typeFor(producer);
        Expression* expression = nullptr;
        switch (kind) {
            case ExpressionKind::IntegerLiteral:
                expression = producer.emplace<IntegerLiteral>(producer, type, bits, true,
                                                              SourceRange{});
                break;
            case ExpressionKind::RealLiteral:
                expression = producer.emplace<RealLiteral>(type, real, SourceRange{});
                break;
            case ExpressionKind::TimeLiteral:
                expression = producer.emplace<TimeLiteral>(type, 12.5, scale, SourceRange{});
                break;
            case ExpressionKind::UnbasedUnsizedIntegerLiteral:
                expression = producer.emplace<UnbasedUnsizedIntegerLiteral>(type, logic_t::z,
                                                                            SourceRange{});
                break;
            case ExpressionKind::NullLiteral:
                expression = producer.emplace<NullLiteral>(type, SourceRange{});
                break;
            case ExpressionKind::UnboundedLiteral:
                expression = producer.emplace<UnboundedLiteral>(type, SourceRange{});
                break;
            default:
                FAIL("unexpected literal kind");
        }
        auto captured = LiteralSnapshotAccess::capture(producer, *expression);
        REQUIRE(captured);
        snapshot = std::move(*captured);
        if (wire)
            image = captureImage(producer, *expression);
    }
    Compilation destination;
    snapshot.common.type = &typeFor(destination);
    if (wire) {
        auto decoded = restoreImage(destination, image, kind, *snapshot.common.type);
        REQUIRE(decoded);
        snapshot = std::move(*decoded);
        if (kind == ExpressionKind::IntegerLiteral) {
            auto wrong = image;
            wrong.values[0] = real_t{1.0};
            CHECK_FALSE(restoreImage(destination, wrong, kind, *snapshot.common.type));
        }
    }
    auto restored = LiteralSnapshotAccess::restore(destination, snapshot);
    REQUIRE(restored);
    image = {};
    CHECK((*restored)->kind == kind);
    CHECK((*restored)->type == snapshot.common.type);
    CHECK((*restored)->getConstant() == nullptr);
    switch (kind) {
        case ExpressionKind::IntegerLiteral:
            CHECK(exactlyEqual((*restored)->as<IntegerLiteral>().getValue(), bits));
            CHECK((*restored)->as<IntegerLiteral>().isDeclaredUnsized);
            break;
        case ExpressionKind::RealLiteral:
            CHECK(std::bit_cast<uint64_t>((*restored)->as<RealLiteral>().getValue()) ==
                  std::bit_cast<uint64_t>(real));
            break;
        case ExpressionKind::TimeLiteral:
            CHECK((*restored)->as<TimeLiteral>().getValue() == 12.5);
            CHECK((*restored)->as<TimeLiteral>().getScale() == scale);
            break;
        case ExpressionKind::UnbasedUnsizedIntegerLiteral:
            CHECK((*restored)->as<UnbasedUnsizedIntegerLiteral>().getLiteralValue().value ==
                  logic_t::z.value);
            break;
        default:
            break;
    }
    auto wrong = snapshot;
    wrong.common.kind = ExpressionKind::NamedValue;
    CHECK_FALSE(LiteralSnapshotAccess::restore(destination, wrong));
    wrong = snapshot;
    wrong.value = std::monostate{};
    if (kind != ExpressionKind::NullLiteral && kind != ExpressionKind::UnboundedLiteral)
        CHECK_FALSE(LiteralSnapshotAccess::restore(destination, wrong));
    destination.freeze();
    CHECK_FALSE(LiteralSnapshotAccess::restore(destination, snapshot));
}
