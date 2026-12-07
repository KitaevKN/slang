// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "InvalidExpressionCodec.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool valid(const InvalidExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    return WireEnum<ast::ExpressionKind>::decode(value.common.kind) ==
               ast::ExpressionKind::Invalid &&
           validateExpressionState(value.common, builtins) &&
           validateReference(value.child, RecordDomain::Object, true, builtins);
}

bool readPayload(std::span<const byte> bytes, std::span<const byte>& common, Reference& child) {
    BinaryReader reader(bytes);
    uint64_t size, kind;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    return prefix.read(kind, 4) &&
           WireEnum<ast::ExpressionKind>::decode(uint32_t(kind)) == ast::ExpressionKind::Invalid &&
           readReferenceShape(reader, child, RecordDomain::Object, true) && !reader.remaining();
}
} // namespace

bool validateInvalidExpressionPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    Reference child;
    return readPayload(bytes, common, child);
}

nonstd::expected<std::vector<byte>, std::string> encodeInvalidExpressionPayload(
    const InvalidExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid error expression state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto child = encodeReference(value.child, RecordDomain::Object, true, builtins);
    if (!child)
        return nonstd::make_unexpected(child.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    bytes.insert(bytes.end(), child->begin(), child->end());
    return bytes;
}

nonstd::expected<InvalidExpressionPayload, std::string> decodeInvalidExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    InvalidExpressionPayload result;
    std::span<const byte> common;
    if (!readPayload(bytes, common, result.child))
        return nonstd::make_unexpected("invalid error expression framing"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid error expression references"s);
    return result;
}

nonstd::expected<InvalidExpressionPayload, std::string> captureInvalidExpression(
    const ast::Compilation& compilation, const ast::InvalidExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> reference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto snapshot = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    if (snapshot->constant && *snapshot->constant)
        return nonstd::make_unexpected("invalid expression has a successful cached value"s);
    auto common = captureExpressionPayload(*snapshot, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    InvalidExpressionPayload result{std::move(*common), {}};
    if (expression.child) {
        auto child = reference(*expression.child);
        if (!child)
            return nonstd::make_unexpected(child.error());
        if (child->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing invalid expression child identity"s);
        result.child = *child;
    }
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid error expression capture references"s);
    return result;
}

nonstd::expected<InvalidExpressionSnapshot, std::string> decodeInvalidExpressionSnapshot(
    const InvalidExpressionPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid error expression restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    InvalidExpressionSnapshot result{std::move(*common), nullptr};
    if (result.common.constant && *result.common.constant)
        return nonstd::make_unexpected("invalid expression has a successful cached value"s);
    if (value.child.tag != ReferenceTag::Null) {
        result.child = resolveExpression(value.child);
        if (!result.child)
            return nonstd::make_unexpected("invalid error expression child target"s);
    }
    return result;
}

} // namespace slang::serialization::detail
