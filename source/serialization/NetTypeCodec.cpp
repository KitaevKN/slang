// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "NetTypeCodec.h"

#include "slang/ast/symbols/SubroutineSymbols.h"

namespace slang::serialization::detail {

nonstd::expected<NetTypePayload, std::string> captureNetType(
    const ast::Compilation& compilation, const ast::NetType& type,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (type.name.size() > maxNameBytes || compilation.getAttributes(type).size() > maxAttributes)
        return nonstd::make_unexpected("net type capture limit exceeded"s);
    auto snapshot = NetTypeSnapshotAccess::capture(compilation, type);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto declared = declaredType(type.declaredType);
    if (!declared)
        return nonstd::make_unexpected(declared.error());
    if (declared->tag != ReferenceTag::Local || declared->domain != RecordDomain::Object ||
        !declared->value)
        return nonstd::make_unexpected("net type declared type must be a local identity"s);
    NetTypePayload result;
    result.common = std::move(*common);
    result.declaredType = ObjectId{declared->value};
    result.resolverInitialized = snapshot->resolver.has_value();
    result.aliasInitialized = snapshot->aliasTarget.has_value();
    auto intern = [&](const ast::Symbol* symbol,
                      Reference& ref) -> nonstd::expected<void, std::string> {
        if (symbol) {
            auto value = context.symbol(*symbol);
            if (!value)
                return nonstd::make_unexpected(value.error());
            if (value->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing net type cache identity"s);
            ref = *value;
        }
        return {};
    };
    if (snapshot->resolver) {
        auto status = intern(*snapshot->resolver, result.resolver);
        if (!status)
            return nonstd::make_unexpected(status.error());
    }
    if (snapshot->aliasTarget) {
        auto status = intern(*snapshot->aliasTarget, result.aliasTarget);
        if (!status)
            return nonstd::make_unexpected(status.error());
    }
    if (!validateNetTypeState(result, builtins))
        return nonstd::make_unexpected("invalid net type references"s);
    return result;
}

nonstd::expected<NetTypeSnapshot, std::string> decodeNetTypeSnapshot(
    const NetTypePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (!validateNetTypeState(value, builtins))
        return nonstd::make_unexpected("invalid net type state"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    NetTypeSnapshot result;
    result.common = std::move(*common);
    if (value.resolverInitialized) {
        result.resolver = nullptr;
        if (value.resolver.tag != ReferenceTag::Null) {
            auto symbol = context.symbol(value.resolver);
            if (!symbol || symbol->kind != ast::SymbolKind::Subroutine)
                return nonstd::make_unexpected("net type resolver is not a subroutine"s);
            result.resolver = &symbol->as<ast::SubroutineSymbol>();
        }
    }
    if (value.aliasInitialized) {
        result.aliasTarget = nullptr;
        if (value.aliasTarget.tag != ReferenceTag::Null) {
            auto symbol = context.symbol(value.aliasTarget);
            if (!symbol || symbol->kind != ast::SymbolKind::NetType)
                return nonstd::make_unexpected("net type alias target has incorrect kind"s);
            result.aliasTarget = &symbol->as<ast::NetType>();
        }
    }
    return result;
}

} // namespace slang::serialization::detail
