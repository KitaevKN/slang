// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConstantValueCodec.h"

#include "RecordIO.h"
#include <bit>
#include <limits>

#include "slang/serialization/CompiledUnitFormat.h"

namespace slang::serialization::detail {
namespace {
static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559);
static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);

bool validShape(ConstantKind kind, bool active, uint64_t bits, StringId string, uint64_t count) {
    if (active && kind != ConstantKind::Union)
        return false;
    if (string.value && kind != ConstantKind::String)
        return false;
    switch (kind) {
        case ConstantKind::Real:
            return !count;
        case ConstantKind::ShortReal:
            return bits <= UINT32_MAX && !count;
        case ConstantKind::String:
            return !bits && string.value && !count;
        case ConstantKind::Elements:
            return !bits;
        case ConstantKind::Map:
            return !bits && count && count % 2 == 1;
        case ConstantKind::Queue:
            return bits <= UINT32_MAX;
        case ConstantKind::Union:
            return count == 1 && bits <= UINT32_MAX && (active || !bits);
        case ConstantKind::Invalid:
        case ConstantKind::Null:
        case ConstantKind::Unbounded:
            return !bits && !count;
        default:
            return false;
    }
}

bool readPayload(std::span<const byte> bytes, ConstantPayload* output, uint64_t budget) {
    BinaryReader reader(bytes);
    uint64_t kind, count;
    ConstantPayload value;
    if (!reader.read(kind, 1) || !readBool(reader, value.hasActiveMember) || !reader.readZeros(6) ||
        !reader.read(value.bits, 8) || !readId(reader, value.string, true) ||
        !readCount(reader, count, 8, budget))
        return false;
    value.kind = ConstantKind(kind);
    if (!validShape(value.kind, value.hasActiveMember, value.bits, value.string, count))
        return false;
    if (output)
        value.children.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        ValueId id;
        if (!readId(reader, id))
            return false;
        if (output)
            value.children.push_back(id);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateConstantPayload(std::span<const byte> payload) {
    return readPayload(payload, nullptr, UINT64_MAX);
}

nonstd::expected<std::vector<byte>, std::string> encodeConstantPayload(
    const ConstantPayload& value) {
    if (!validShape(value.kind, value.hasActiveMember, value.bits, value.string,
                    value.children.size()))
        return nonstd::make_unexpected("invalid constant value shape"s);
    std::vector<byte> bytes;
    appendInteger(bytes, uint8_t(value.kind), 1);
    appendInteger(bytes, value.hasActiveMember, 1);
    appendInteger(bytes, 0, 6);
    appendInteger(bytes, value.bits, 8);
    writeId(bytes, value.string);
    appendInteger(bytes, value.children.size(), 8);
    for (auto id : value.children) {
        if (!id.value)
            return nonstd::make_unexpected("absent constant child identity"s);
        writeId(bytes, id);
    }
    return bytes;
}

nonstd::expected<ConstantPayload, std::string> decodeConstantPayload(std::span<const byte> payload,
                                                                     uint64_t maxChildren) {
    ConstantPayload value;
    if (!readPayload(payload, nullptr, maxChildren) || !readPayload(payload, &value, maxChildren))
        return nonstd::make_unexpected("invalid constant payload or child limit"s);
    return value;
}

nonstd::expected<OwnedRecord, std::string> encodeConstantValue(
    const ConstantValue& value, ValueId id,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue) {
    if (!id.value)
        return nonstd::make_unexpected("absent constant identity"s);
    if (value.isInteger())
        return OwnedRecord{RecordKind::IntegerValue, id.value, encodeInteger(value.integer())};
    ConstantPayload result;
    auto child = [&](const ConstantValue& input) {
        auto ref = internValue(input);
        if (!ref || !ref->value)
            return false;
        result.children.push_back(*ref);
        return true;
    };
    bool success = std::visit(
        [&](auto& input) {
            using T = std::decay_t<decltype(input)>;
            if constexpr (std::is_same_v<T, std::monostate>)
                result.kind = ConstantKind::Invalid;
            else if constexpr (std::is_same_v<T, SVInt>)
                return false;
            else if constexpr (std::is_same_v<T, real_t>) {
                result.kind = ConstantKind::Real;
                result.bits = std::bit_cast<uint64_t>(input.v);
            }
            else if constexpr (std::is_same_v<T, shortreal_t>) {
                result.kind = ConstantKind::ShortReal;
                result.bits = std::bit_cast<uint32_t>(input.v);
            }
            else if constexpr (std::is_same_v<T, ConstantValue::NullPlaceholder>)
                result.kind = ConstantKind::Null;
            else if constexpr (std::is_same_v<T, ConstantValue::UnboundedPlaceholder>)
                result.kind = ConstantKind::Unbounded;
            else if constexpr (std::is_same_v<T, std::string>) {
                result.kind = ConstantKind::String;
                auto ref = internString(input);
                if (!ref || !ref->value)
                    return false;
                result.string = *ref;
            }
            else if constexpr (std::is_same_v<T, ConstantValue::Elements>) {
                result.kind = ConstantKind::Elements;
                for (auto& element : input)
                    if (!child(element))
                        return false;
            }
            else if constexpr (std::is_same_v<T, ConstantValue::Map>) {
                if (!input)
                    return false;
                result.kind = ConstantKind::Map;
                if (!child(input->defaultValue))
                    return false;
                for (auto& [key, element] : *input)
                    if (!child(key) || !child(element))
                        return false;
            }
            else if constexpr (std::is_same_v<T, ConstantValue::Queue>) {
                if (!input)
                    return false;
                result.kind = ConstantKind::Queue;
                result.bits = input->maxBound;
                for (auto& element : *input)
                    if (!child(element))
                        return false;
            }
            else if constexpr (std::is_same_v<T, ConstantValue::Union>) {
                if (!input)
                    return false;
                result.kind = ConstantKind::Union;
                result.hasActiveMember = input->activeMember.has_value();
                result.bits = input->activeMember.value_or(0);
                if (!child(input->value))
                    return false;
            }
            else
                static_assert(std::is_void_v<T>, "Missing constant value variant");
            return true;
        },
        value.getVariant());
    if (!success)
        return nonstd::make_unexpected("unsupported constant state or unresolved child"s);
    auto bytes = encodeConstantPayload(result);
    if (!bytes)
        return nonstd::make_unexpected(bytes.error());
    return OwnedRecord{RecordKind::ConstantValue, id.value, std::move(*bytes)};
}

nonstd::expected<ConstantValue, std::string> decodeConstantValue(
    RecordKind kind, std::span<const byte> payload,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    function_ref<nonstd::expected<ConstantValue, std::string>(ValueId)> resolveValue,
    uint64_t maxChildren, uint64_t maxStringBytes, bitwidth_t maxIntegerBits) {
    if (kind == RecordKind::IntegerValue) {
        SVInt value;
        if (decodeInteger(payload, value, maxIntegerBits) != IntegerDecodeError::None)
            return nonstd::make_unexpected("invalid constant integer or width limit"s);
        return ConstantValue(std::move(value));
    }
    if (kind != RecordKind::ConstantValue)
        return nonstd::make_unexpected("wrong constant record kind"s);
    auto value = decodeConstantPayload(payload, maxChildren);
    if (!value)
        return nonstd::make_unexpected(value.error());
    switch (value->kind) {
        case ConstantKind::Invalid:
            return ConstantValue{};
        case ConstantKind::Null:
            return ConstantValue(ConstantValue::NullPlaceholder{});
        case ConstantKind::Unbounded:
            return ConstantValue(ConstantValue::UnboundedPlaceholder{});
        case ConstantKind::Real:
            return ConstantValue(real_t(std::bit_cast<double>(value->bits)));
        case ConstantKind::ShortReal:
            return ConstantValue(shortreal_t(std::bit_cast<float>(uint32_t(value->bits))));
        case ConstantKind::String: {
            auto text = resolveString(value->string);
            if (!text || text->size() > maxStringBytes)
                return nonstd::make_unexpected("missing constant string or text limit"s);
            return ConstantValue(std::string(*text));
        }
        default:
            break;
    }
    ConstantValue::Elements elements;
    elements.reserve(value->children.size());
    for (auto id : value->children) {
        auto child = resolveValue(id);
        if (!child)
            return nonstd::make_unexpected(child.error());
        elements.push_back(std::move(*child));
    }
    switch (value->kind) {
        case ConstantKind::Elements:
            return ConstantValue(std::move(elements));
        case ConstantKind::Queue: {
            SVQueue queue;
            queue.maxBound = uint32_t(value->bits);
            for (auto& child : elements)
                queue.push_back(std::move(child));
            return ConstantValue(std::move(queue));
        }
        case ConstantKind::Union: {
            SVUnion result;
            result.value = std::move(elements[0]);
            if (value->hasActiveMember)
                result.activeMember = uint32_t(value->bits);
            return ConstantValue(std::move(result));
        }
        case ConstantKind::Map: {
            AssociativeArray map;
            map.defaultValue = std::move(elements[0]);
            for (size_t i = 1; i < elements.size(); i += 2) {
                // Preserve serialized native order; never silently merge keys.
                if (!map.empty() && !(map.rbegin()->first < elements[i]))
                    return nonstd::make_unexpected("unordered or duplicate constant map key"s);
                auto [it, inserted] = map.emplace(std::move(elements[i]),
                                                  std::move(elements[i + 1]));
                if (!inserted)
                    return nonstd::make_unexpected("duplicate constant map key"s);
            }
            return ConstantValue(std::move(map));
        }
        default:
            return nonstd::make_unexpected("invalid constant kind"s);
    }
}

} // namespace slang::serialization::detail
