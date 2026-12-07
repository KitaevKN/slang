// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PatternRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, ast::PatternKind kind, PatternPayload* output,
                 uint64_t budget) {
    BinaryReader reader(bytes);
    PatternPayload value;
    uint64_t length, code, count;
    std::span<const byte> common;
    if (!reader.read(length, 8) || length != 32 || !reader.readBytes(length, common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(code, 4) || WireEnum<ast::PatternKind>::decode(uint32_t(code)) != kind ||
        !prefix.readZeros(4) || !readId(prefix, value.common.syntax, true) ||
        !readId(prefix, value.common.start, true) || !readId(prefix, value.common.end, true))
        return false;
    value.common.kind = uint32_t(code);
    switch (kind) {
        case ast::PatternKind::Invalid:
            if (!readReferenceShape(reader, value.child, RecordDomain::Object, true))
                return false;
            break;
        case ast::PatternKind::Wildcard:
            break;
        case ast::PatternKind::Constant:
            if (!readReferenceShape(reader, value.expression, RecordDomain::Object, false))
                return false;
            break;
        case ast::PatternKind::Variable:
            if (!readReferenceShape(reader, value.symbol, RecordDomain::Object, false))
                return false;
            break;
        case ast::PatternKind::Tagged:
            if (!readReferenceShape(reader, value.symbol, RecordDomain::Object, false) ||
                !readReferenceShape(reader, value.child, RecordDomain::Object, true))
                return false;
            break;
        case ast::PatternKind::Structure:
            if (!readCount(reader, count, 32, budget))
                return false;
            for (uint64_t i = 0; i < count; i++) {
                PatternPayload::Field field;
                if (!readReferenceShape(reader, field.symbol, RecordDomain::Object, false) ||
                    !readReferenceShape(reader, field.pattern, RecordDomain::Object, false))
                    return false;
                if (output)
                    value.fields.push_back(field);
            }
            break;
        default:
            return false;
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

std::optional<RecordKind> getPatternRecordKind(ast::PatternKind kind) {
    switch (kind) {
        case ast::PatternKind::Invalid:
            return RecordKind::InvalidPattern;
        case ast::PatternKind::Wildcard:
            return RecordKind::WildcardPattern;
        case ast::PatternKind::Constant:
            return RecordKind::ConstantPattern;
        case ast::PatternKind::Variable:
            return RecordKind::VariablePattern;
        case ast::PatternKind::Tagged:
            return RecordKind::TaggedPattern;
        case ast::PatternKind::Structure:
            return RecordKind::StructurePattern;
        default:
            return std::nullopt;
    }
}

std::optional<ast::PatternKind> getPatternKind(RecordKind kind) {
    switch (kind) {
        case RecordKind::InvalidPattern:
            return ast::PatternKind::Invalid;
        case RecordKind::WildcardPattern:
            return ast::PatternKind::Wildcard;
        case RecordKind::ConstantPattern:
            return ast::PatternKind::Constant;
        case RecordKind::VariablePattern:
            return ast::PatternKind::Variable;
        case RecordKind::TaggedPattern:
            return ast::PatternKind::Tagged;
        case RecordKind::StructurePattern:
            return ast::PatternKind::Structure;
        default:
            return std::nullopt;
    }
}

bool validateInvalidPatternPayload(std::span<const byte> bytes) {
    return readPayload(bytes, ast::PatternKind::Invalid, nullptr, UINT64_MAX);
}
bool validateWildcardPatternPayload(std::span<const byte> bytes) {
    return readPayload(bytes, ast::PatternKind::Wildcard, nullptr, UINT64_MAX);
}
bool validateConstantPatternPayload(std::span<const byte> bytes) {
    return readPayload(bytes, ast::PatternKind::Constant, nullptr, UINT64_MAX);
}
bool validateVariablePatternPayload(std::span<const byte> bytes) {
    return readPayload(bytes, ast::PatternKind::Variable, nullptr, UINT64_MAX);
}
bool validateTaggedPatternPayload(std::span<const byte> bytes) {
    return readPayload(bytes, ast::PatternKind::Tagged, nullptr, UINT64_MAX);
}
bool validateStructurePatternPayload(std::span<const byte> bytes) {
    return readPayload(bytes, ast::PatternKind::Structure, nullptr, UINT64_MAX);
}

bool validatePatternState(const PatternPayload& value, std::span<const BuiltinReference> builtins) {
    auto kind = WireEnum<ast::PatternKind>::decode(value.common.kind);
    if (!kind)
        return false;
    auto required = [&](const Reference& ref) {
        return validateReference(ref, RecordDomain::Object, false, builtins);
    };
    if (*kind == ast::PatternKind::Constant ? !required(value.expression)
                                            : value.expression != Reference{})
        return false;
    if (*kind == ast::PatternKind::Variable || *kind == ast::PatternKind::Tagged) {
        if (!required(value.symbol))
            return false;
    }
    else if (value.symbol != Reference{})
        return false;
    if (*kind == ast::PatternKind::Invalid || *kind == ast::PatternKind::Tagged) {
        if (!validateReference(value.child, RecordDomain::Object, true, builtins))
            return false;
    }
    else if (value.child != Reference{})
        return false;
    if (*kind != ast::PatternKind::Structure)
        return value.fields.empty();
    for (auto& field : value.fields)
        if (!required(field.symbol) || !required(field.pattern))
            return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodePatternPayload(
    const PatternPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validatePatternState(value, builtins))
        return nonstd::make_unexpected("invalid pattern state"s);
    std::vector<byte> bytes;
    appendInteger(bytes, 32, 8);
    appendInteger(bytes, value.common.kind, 4);
    appendInteger(bytes, 0, 4);
    writeId(bytes, value.common.syntax);
    writeId(bytes, value.common.start);
    writeId(bytes, value.common.end);
    auto writeReference = [&](const Reference& ref, bool nullable) {
        auto encoded = encodeReference(ref, RecordDomain::Object, nullable, builtins);
        if (!encoded)
            return false;
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
        return true;
    };
    auto kind = *WireEnum<ast::PatternKind>::decode(value.common.kind);
    bool valid = true;
    switch (kind) {
        case ast::PatternKind::Invalid:
            valid = writeReference(value.child, true);
            break;
        case ast::PatternKind::Wildcard:
            break;
        case ast::PatternKind::Constant:
            valid = writeReference(value.expression, false);
            break;
        case ast::PatternKind::Variable:
            valid = writeReference(value.symbol, false);
            break;
        case ast::PatternKind::Tagged:
            valid = writeReference(value.symbol, false) && writeReference(value.child, true);
            break;
        case ast::PatternKind::Structure:
            appendInteger(bytes, value.fields.size(), 8);
            for (auto& field : value.fields)
                if (!writeReference(field.symbol, false) || !writeReference(field.pattern, false))
                    return nonstd::make_unexpected("invalid structure pattern references"s);
            break;
        default:
            valid = false;
            break;
    }
    if (!valid)
        return nonstd::make_unexpected("invalid pattern references"s);
    return bytes;
}

nonstd::expected<PatternPayload, std::string> decodePatternPayload(
    std::span<const byte> bytes, ast::PatternKind kind, std::span<const BuiltinReference> builtins,
    uint64_t maxFields) {
    PatternPayload value;
    if (!readPayload(bytes, kind, &value, maxFields))
        return nonstd::make_unexpected("invalid pattern framing or count"s);
    if (!validatePatternState(value, builtins))
        return nonstd::make_unexpected("invalid pattern references"s);
    return value;
}

} // namespace slang::serialization::detail
