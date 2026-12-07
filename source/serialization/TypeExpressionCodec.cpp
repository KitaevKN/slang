// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TypeExpressionCodec.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

#include "slang/ast/types/Type.h"

namespace slang::serialization::detail {
namespace {
using ast::ExpressionKind;
bool valid(const TypeExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateExpressionState(value.common, builtins))
        return false;
    auto kind = WireEnum<ExpressionKind>::decode(value.common.kind);
    if (kind == ExpressionKind::DataType)
        return value.targetType == Reference{};
    return kind == ExpressionKind::TypeReference &&
           validateReference(value.targetType, RecordDomain::Object, false, builtins);
}

bool readPayload(std::span<const byte> bytes, ExpressionKind kind, std::span<const byte>& common,
                 Reference& target) {
    if (kind != ExpressionKind::DataType && kind != ExpressionKind::TypeReference)
        return false;
    BinaryReader reader(bytes);
    uint64_t size, code;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(code, 4) || WireEnum<ExpressionKind>::decode(uint32_t(code)) != kind)
        return false;
    return (kind == ExpressionKind::DataType ||
            readReferenceShape(reader, target, RecordDomain::Object, false)) &&
           !reader.remaining();
}
} // namespace

bool validateDataTypeExpressionPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    Reference target;
    return readPayload(bytes, ExpressionKind::DataType, common, target);
}

bool validateTypeReferenceExpressionPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    Reference target;
    return readPayload(bytes, ExpressionKind::TypeReference, common, target);
}

nonstd::expected<std::vector<byte>, std::string> encodeTypeExpressionPayload(
    const TypeExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid type expression state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    if (WireEnum<ExpressionKind>::decode(value.common.kind) == ExpressionKind::TypeReference) {
        auto target = encodeReference(value.targetType, RecordDomain::Object, false, builtins);
        if (!target)
            return nonstd::make_unexpected(target.error());
        bytes.insert(bytes.end(), target->begin(), target->end());
    }
    return bytes;
}

nonstd::expected<TypeExpressionPayload, std::string> decodeTypeExpressionPayload(
    std::span<const byte> bytes, ExpressionKind kind, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    TypeExpressionPayload result;
    std::span<const byte> common;
    if (!readPayload(bytes, kind, common, result.targetType))
        return nonstd::make_unexpected("invalid type expression framing"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid type expression references"s);
    return result;
}

nonstd::expected<TypeExpressionPayload, std::string> captureTypeExpression(
    const ast::Compilation& compilation, const ast::Expression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto snapshot = TypeExpressionSnapshotAccess::capture(compilation, expression);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(snapshot->common, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    TypeExpressionPayload result{std::move(*common), {}};
    if (snapshot->targetType) {
        auto target = context.symbol(*snapshot->targetType);
        if (!target)
            return nonstd::make_unexpected(target.error());
        result.targetType = *target;
    }
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid type expression capture references"s);
    return result;
}

nonstd::expected<TypeExpressionSnapshot, std::string> decodeTypeExpressionSnapshot(
    const TypeExpressionPayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid type expression restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    if (common->constant && *common->constant)
        return nonstd::make_unexpected("type expression has a successful cached value"s);
    TypeExpressionSnapshot result{std::move(*common), nullptr};
    if (result.common.kind == ExpressionKind::TypeReference) {
        auto target = context.symbol(value.targetType);
        if (!target || !target->isType())
            return nonstd::make_unexpected("type expression target is not a type"s);
        result.targetType = &target->as<ast::Type>();
    }
    return result;
}

} // namespace slang::serialization::detail
