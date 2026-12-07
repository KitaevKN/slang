// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "MethodPrototypeCodec.h"

#include "MethodFlagsCodec.h"
#include "SlcuWireEnums.h"

#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {

nonstd::expected<MethodPrototypePayload, std::string> captureMethodPrototype(
    const ast::Compilation& compilation, const ast::MethodPrototypeSymbol& prototype,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto state = MethodPrototypeSnapshotAccess::capture(compilation, prototype, maxEntries,
                                                        maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto common = captureSymbolPayload(state->common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto type = declaredType(prototype.declaredReturnType);
    if (!type)
        return nonstd::make_unexpected(type.error());
    if (type->tag != ReferenceTag::Local || type->domain != RecordDomain::Object || !type->value)
        return nonstd::make_unexpected("prototype return declaration must have a local identity"s);
    auto kind = WireEnum<ast::SubroutineKind>::encode(state->subroutineKind);
    auto visibility = WireEnum<ast::Visibility>::encode(state->visibility);
    auto flags = encodeMethodFlags(state->flags);
    if (!kind || !visibility || !flags)
        return nonstd::make_unexpected("unknown method prototype enum or flags"s);
    MethodPrototypePayload result;
    result.common = std::move(*common);
    result.declaredType = ObjectId{type->value};
    result.subroutineKind = *kind;
    result.visibility = *visibility;
    result.flags = *flags;
    result.subroutineInitialized = state->subroutine.has_value();
    result.needsMatchCheck = state->needsMatchCheck;
    auto symbol = [&](const ast::Symbol* native,
                      Reference& ref) -> nonstd::expected<void, std::string> {
        if (native) {
            auto captured = context.symbol(*native);
            if (!captured)
                return nonstd::make_unexpected(captured.error());
            if (captured->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing method prototype symbol identity"s);
            ref = *captured;
        }
        return {};
    };
    auto status = symbol(state->subroutine.value_or(nullptr), result.subroutine);
    if (!status)
        return nonstd::make_unexpected(status.error());
    status = symbol(state->overrides, result.overrides);
    if (!status)
        return nonstd::make_unexpected(status.error());
    auto list = [&](const auto& source, auto& target) -> nonstd::expected<void, std::string> {
        for (auto native : source) {
            Reference ref;
            auto captured = symbol(native, ref);
            if (!captured)
                return nonstd::make_unexpected(captured.error());
            target.push_back(ref);
        }
        return {};
    };
    status = list(state->arguments, result.arguments);
    if (!status)
        return nonstd::make_unexpected(status.error());
    status = list(state->externImplementations, result.externImplementations);
    if (!status)
        return nonstd::make_unexpected(status.error());
    if (!validateMethodPrototypeState(result, builtins))
        return nonstd::make_unexpected("invalid method prototype references"s);
    return result;
}

nonstd::expected<MethodPrototypeSnapshot, std::string> decodeMethodPrototypeSnapshot(
    const MethodPrototypePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (value.arguments.size() > maxEntries ||
        value.externImplementations.size() > maxEntries - value.arguments.size() ||
        !validateMethodPrototypeState(value, builtins))
        return nonstd::make_unexpected("invalid method prototype state or list limit"s);
    auto common = restoreSymbolPayload(
        value.common, context,
        maxEntries - value.arguments.size() - value.externImplementations.size(), maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    MethodPrototypeSnapshot result;
    result.common = std::move(*common);
    result.subroutineKind = *WireEnum<ast::SubroutineKind>::decode(value.subroutineKind);
    result.visibility = *WireEnum<ast::Visibility>::decode(value.visibility);
    result.flags = *decodeMethodFlags(value.flags);
    result.needsMatchCheck = value.needsMatchCheck;
    auto symbol = [&]<typename T>(const Reference& ref,
                                  const T*& target) -> nonstd::expected<void, std::string> {
        if (ref.tag != ReferenceTag::Null) {
            auto native = context.symbol(ref);
            target = native ? native->as_if<T>() : nullptr;
            if (!target)
                return nonstd::make_unexpected("missing or incorrect method prototype target"s);
        }
        return {};
    };
    if (value.subroutineInitialized) {
        const ast::SubroutineSymbol* target = nullptr;
        auto status = symbol(value.subroutine, target);
        if (!status)
            return nonstd::make_unexpected(status.error());
        result.subroutine = target;
    }
    if (value.overrides.tag != ReferenceTag::Null) {
        result.overrides = context.symbol(value.overrides);
        if (!result.overrides || (result.overrides->kind != ast::SymbolKind::Subroutine &&
                                  result.overrides->kind != ast::SymbolKind::MethodPrototype))
            return nonstd::make_unexpected("incorrect method prototype override target"s);
    }
    auto list =
        [&]<typename T>(const std::vector<Reference>& source,
                        std::vector<const T*>& target) -> nonstd::expected<void, std::string> {
        for (auto ref : source) {
            const T* native = nullptr;
            auto status = symbol(ref, native);
            if (!status)
                return nonstd::make_unexpected(status.error());
            target.push_back(native);
        }
        return {};
    };
    auto status = list(value.arguments, result.arguments);
    if (!status)
        return nonstd::make_unexpected(status.error());
    status = list(value.externImplementations, result.externImplementations);
    if (!status)
        return nonstd::make_unexpected(status.error());
    return result;
}

} // namespace slang::serialization::detail
