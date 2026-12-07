// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SelectExpressionRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

bool validateSelectExpressionState(const SelectExpressionPayload& value,
                                   std::span<const BuiltinReference> builtins) {
    if (!validateExpressionState(value.common, builtins) ||
        !validateReference(value.value, RecordDomain::Object, false, builtins) ||
        !validateReference(value.left, RecordDomain::Object, false, builtins))
        return false;
    auto kind = WireEnum<ast::ExpressionKind>::decode(value.common.kind);
    if (kind == ast::ExpressionKind::ElementSelect)
        return value.selectionKind == 0 && value.right == Reference{};
    return kind == ast::ExpressionKind::RangeSelect &&
           WireEnum<ast::RangeSelectionKind>::decode(value.selectionKind).has_value() &&
           validateReference(value.right, RecordDomain::Object, false, builtins);
}

namespace {
bool readPayload(std::span<const byte> bytes, ast::ExpressionKind kind,
                 std::span<const byte>& common, SelectExpressionPayload& value) {
    if (kind != ast::ExpressionKind::ElementSelect && kind != ast::ExpressionKind::RangeSelect)
        return false;
    BinaryReader reader(bytes);
    uint64_t size, code, flags, selection;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(code, 4) || WireEnum<ast::ExpressionKind>::decode(uint32_t(code)) != kind ||
        !reader.read(flags, 4) || flags > 1 || !reader.read(selection, 4))
        return false;
    if (kind == ast::ExpressionKind::ElementSelect) {
        if (selection)
            return false;
    }
    else if (!WireEnum<ast::RangeSelectionKind>::decode(uint32_t(selection)))
        return false;
    value.warned = flags != 0;
    value.selectionKind = uint32_t(selection);
    return readReferenceShape(reader, value.value, RecordDomain::Object, false) &&
           readReferenceShape(reader, value.left, RecordDomain::Object, false) &&
           (kind == ast::ExpressionKind::ElementSelect ||
            readReferenceShape(reader, value.right, RecordDomain::Object, false)) &&
           !reader.remaining();
}
} // namespace

bool validateElementSelectPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    SelectExpressionPayload value;
    return readPayload(bytes, ast::ExpressionKind::ElementSelect, common, value);
}

bool validateRangeSelectPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    SelectExpressionPayload value;
    return readPayload(bytes, ast::ExpressionKind::RangeSelect, common, value);
}

nonstd::expected<std::vector<byte>, std::string> encodeSelectExpressionPayload(
    const SelectExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateSelectExpressionState(value, builtins))
        return nonstd::make_unexpected("invalid select expression state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    appendInteger(bytes, value.warned, 4);
    appendInteger(bytes, value.selectionKind, 4);
    for (auto ref : {value.value, value.left, value.right}) {
        if (ref.tag == ReferenceTag::Null)
            continue;
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        if (!encoded)
            return nonstd::make_unexpected(encoded.error());
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    return bytes;
}

nonstd::expected<SelectExpressionPayload, std::string> decodeSelectExpressionPayload(
    std::span<const byte> bytes, ast::ExpressionKind kind,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    std::span<const byte> common;
    SelectExpressionPayload result;
    if (!readPayload(bytes, kind, common, result))
        return nonstd::make_unexpected("invalid select expression framing"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!validateSelectExpressionState(result, builtins))
        return nonstd::make_unexpected("invalid select expression references"s);
    return result;
}

} // namespace slang::serialization::detail
