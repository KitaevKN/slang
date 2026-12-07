// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "BinaryExpressionCodec.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/OperatorExpressions.h"

namespace slang::serialization::detail {
namespace {
bool valid(const BinaryExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    return WireEnum<ast::ExpressionKind>::decode(value.common.kind) ==
               ast::ExpressionKind::BinaryOp &&
           validateExpressionState(value.common, builtins) &&
           WireEnum<ast::BinaryOperator>::decode(value.op) &&
           validateReference(value.left, RecordDomain::Object, false, builtins) &&
           validateReference(value.right, RecordDomain::Object, false, builtins);
}

bool readPayload(std::span<const byte> bytes, std::span<const byte>& common,
                 BinaryExpressionPayload& value) {
    BinaryReader reader(bytes);
    uint64_t size, kind, op;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(kind, 4) ||
        WireEnum<ast::ExpressionKind>::decode(uint32_t(kind)) != ast::ExpressionKind::BinaryOp ||
        !reader.read(op, 4) || !reader.readZeros(4) ||
        !readReferenceShape(reader, value.left, RecordDomain::Object, false) ||
        !readReferenceShape(reader, value.right, RecordDomain::Object, false) ||
        !readId(reader, value.opStart, true) || !readId(reader, value.opEnd, true) ||
        reader.remaining())
        return false;
    value.op = uint32_t(op);
    return WireEnum<ast::BinaryOperator>::decode(value.op).has_value();
}
} // namespace

bool validateBinaryExpressionPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    BinaryExpressionPayload value;
    return readPayload(bytes, common, value);
}

nonstd::expected<std::vector<byte>, std::string> encodeBinaryExpressionPayload(
    const BinaryExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid binary expression state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    appendInteger(bytes, value.op, 4);
    appendInteger(bytes, 0, 4);
    for (auto ref : {value.left, value.right}) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        if (!encoded)
            return nonstd::make_unexpected(encoded.error());
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    writeId(bytes, value.opStart);
    writeId(bytes, value.opEnd);
    return bytes;
}

nonstd::expected<BinaryExpressionPayload, std::string> decodeBinaryExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    BinaryExpressionPayload result;
    std::span<const byte> common;
    if (!readPayload(bytes, common, result))
        return nonstd::make_unexpected("invalid binary expression framing"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid binary expression references"s);
    return result;
}

nonstd::expected<BinaryExpressionPayload, std::string> captureBinaryExpression(
    const ast::Compilation& compilation, const ast::BinaryExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto snapshot = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(*snapshot, context, internValue, builtins,
                                           maxAttributes);
    auto op = WireEnum<ast::BinaryOperator>::encode(expression.op);
    if (!common)
        return nonstd::make_unexpected(common.error());
    if (!op)
        return nonstd::make_unexpected("unknown native binary operator"s);
    auto left = reference(expression.left());
    if (!left)
        return nonstd::make_unexpected(left.error());
    auto right = reference(expression.right());
    if (!right)
        return nonstd::make_unexpected(right.error());
    auto start = context.location(expression.opRange.start());
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(expression.opRange.end());
    if (!end)
        return nonstd::make_unexpected(end.error());
    BinaryExpressionPayload result{std::move(*common), *op, *left, *right, *start, *end};
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid binary expression capture references"s);
    return result;
}

nonstd::expected<ast::BinaryExpression*, std::string> restoreBinaryExpression(
    ast::Compilation& compilation, const BinaryExpressionPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    if (compilation.isFrozen() || !valid(value, builtins))
        return nonstd::make_unexpected("invalid binary expression restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto left = resolveExpression(value.left);
    auto right = resolveExpression(value.right);
    if (!left || !right)
        return nonstd::make_unexpected("invalid binary expression operand targets"s);
    auto start = context.location(value.opStart);
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(value.opEnd);
    if (!end)
        return nonstd::make_unexpected(end.error());
    auto expression = compilation.emplace<ast::BinaryExpression>(
        *WireEnum<ast::BinaryOperator>::decode(value.op), *common->type, *left, *right,
        SourceRange{}, SourceRange(*start, *end));
    auto restored = ExpressionSnapshotAccess::restore(compilation, *expression, *common);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    return expression;
}

} // namespace slang::serialization::detail
