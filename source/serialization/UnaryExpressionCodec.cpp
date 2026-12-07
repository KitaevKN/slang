// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "UnaryExpressionCodec.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/OperatorExpressions.h"

namespace slang::serialization::detail {
namespace {
bool valid(const UnaryExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    return WireEnum<ast::ExpressionKind>::decode(value.common.kind) ==
               ast::ExpressionKind::UnaryOp &&
           validateExpressionState(value.common, builtins) &&
           WireEnum<ast::UnaryOperator>::decode(value.op) &&
           validateReference(value.operand, RecordDomain::Object, false, builtins);
}

bool readPayload(std::span<const byte> bytes, std::span<const byte>& common,
                 UnaryExpressionPayload& value) {
    BinaryReader reader(bytes);
    uint64_t size, kind, op;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(kind, 4) ||
        WireEnum<ast::ExpressionKind>::decode(uint32_t(kind)) != ast::ExpressionKind::UnaryOp ||
        !reader.read(op, 4) || !reader.readZeros(4) ||
        !readReferenceShape(reader, value.operand, RecordDomain::Object, false) ||
        !readId(reader, value.opStart, true) || !readId(reader, value.opEnd, true) ||
        reader.remaining())
        return false;
    value.op = uint32_t(op);
    return WireEnum<ast::UnaryOperator>::decode(value.op).has_value();
}
} // namespace

bool validateUnaryExpressionPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    UnaryExpressionPayload value;
    return readPayload(bytes, common, value);
}

nonstd::expected<std::vector<byte>, std::string> encodeUnaryExpressionPayload(
    const UnaryExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid unary expression state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    appendInteger(bytes, value.op, 4);
    appendInteger(bytes, 0, 4);
    auto operand = encodeReference(value.operand, RecordDomain::Object, false, builtins);
    if (!operand)
        return nonstd::make_unexpected(operand.error());
    bytes.insert(bytes.end(), operand->begin(), operand->end());
    writeId(bytes, value.opStart);
    writeId(bytes, value.opEnd);
    return bytes;
}

nonstd::expected<UnaryExpressionPayload, std::string> decodeUnaryExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    UnaryExpressionPayload result;
    std::span<const byte> common;
    if (!readPayload(bytes, common, result))
        return nonstd::make_unexpected("invalid unary expression framing"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid unary expression references"s);
    return result;
}

nonstd::expected<UnaryExpressionPayload, std::string> captureUnaryExpression(
    const ast::Compilation& compilation, const ast::UnaryExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto snapshot = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(*snapshot, context, internValue, builtins,
                                           maxAttributes);
    auto op = WireEnum<ast::UnaryOperator>::encode(expression.op);
    if (!common)
        return nonstd::make_unexpected(common.error());
    if (!op)
        return nonstd::make_unexpected("unknown native binary operator"s);
    auto operand = reference(expression.operand());
    if (!operand)
        return nonstd::make_unexpected(operand.error());
    auto start = context.location(expression.opRange.start());
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(expression.opRange.end());
    if (!end)
        return nonstd::make_unexpected(end.error());
    UnaryExpressionPayload result{std::move(*common), *op, *operand, *start, *end};
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid unary expression capture references"s);
    return result;
}

nonstd::expected<ast::UnaryExpression*, std::string> restoreUnaryExpression(
    ast::Compilation& compilation, const UnaryExpressionPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    if (compilation.isFrozen() || !valid(value, builtins))
        return nonstd::make_unexpected("invalid unary expression restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto operand = resolveExpression(value.operand);
    if (!operand)
        return nonstd::make_unexpected("invalid unary expression operand targets"s);
    auto start = context.location(value.opStart);
    if (!start)
        return nonstd::make_unexpected(start.error());
    auto end = context.location(value.opEnd);
    if (!end)
        return nonstd::make_unexpected(end.error());
    auto expression = compilation.emplace<ast::UnaryExpression>(
        *WireEnum<ast::UnaryOperator>::decode(value.op), *common->type, *operand, SourceRange{},
        SourceRange(*start, *end));
    auto restored = ExpressionSnapshotAccess::restore(compilation, *expression, *common);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    return expression;
}

} // namespace slang::serialization::detail
