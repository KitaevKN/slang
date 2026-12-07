// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TypeAliasCodec.h"

#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

nonstd::expected<TypeAliasPayload, std::string> captureTypeAlias(
    const ast::Compilation& compilation, const ast::TypeAliasType& type,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (type.name.size() > maxNameBytes || compilation.getAttributes(type).size() > maxAttributes)
        return nonstd::make_unexpected("type alias capture limit exceeded"s);
    auto snapshot = TypeAliasSnapshotAccess::capture(compilation, type);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->type.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto visibility = WireEnum<ast::Visibility>::encode(snapshot->visibility);
    if (!visibility)
        return nonstd::make_unexpected("invalid type alias visibility"s);
    TypeAliasPayload result;
    result.common = std::move(*common);
    result.visibility = *visibility;
    result.declaredInterfaceBased = snapshot->declaredInterfaceBased;
    auto target = declaredType(type.targetType);
    if (!target)
        return nonstd::make_unexpected(target.error());
    if (target->tag != ReferenceTag::Local || target->domain != RecordDomain::Object ||
        !target->value)
        return nonstd::make_unexpected("type alias target must be an embedded local identity"s);
    result.targetType = ObjectId{target->value};
    auto intern = [&](const ast::Symbol* symbol,
                      Reference& ref) -> nonstd::expected<void, std::string> {
        if (symbol) {
            auto value = context.symbol(*symbol);
            if (!value)
                return nonstd::make_unexpected(value.error());
            if (value->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing type alias referent identity"s);
            ref = *value;
        }
        return {};
    };
    if (auto status = intern(snapshot->type.canonical, result.canonical); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = intern(snapshot->firstForward, result.firstForward); !status)
        return nonstd::make_unexpected(status.error());
    if (!validateTypeAliasState(result, builtins))
        return nonstd::make_unexpected("invalid type alias references"s);
    return result;
}

nonstd::expected<TypeAliasSnapshot, std::string> decodeTypeAliasSnapshot(
    const TypeAliasPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (value.common.attributes.size() > maxAttributes || !validateTypeAliasState(value, builtins))
        return nonstd::make_unexpected("invalid type alias state or attribute limit"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    TypeAliasSnapshot result;
    result.type.common = std::move(*common);
    result.visibility = *WireEnum<ast::Visibility>::decode(value.visibility);
    result.declaredInterfaceBased = value.declaredInterfaceBased;
    if (value.canonical.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.canonical);
        if (!symbol || !(result.type.canonical = symbol->as_if<ast::Type>()) ||
            symbol->kind == ast::SymbolKind::TypeAlias)
            return nonstd::make_unexpected(
                "type alias canonical referent is not a canonical type"s);
    }
    if (value.firstForward.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.firstForward);
        if (!symbol || !(result.firstForward = symbol->as_if<ast::ForwardingTypedefSymbol>()))
            return nonstd::make_unexpected("type alias forward referent is not a forward typedef"s);
    }
    return result;
}

} // namespace slang::serialization::detail
