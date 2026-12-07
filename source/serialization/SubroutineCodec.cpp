// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SubroutineCodec.h"

#include "MethodFlagsCodec.h"
#include "SlcuWireEnums.h"

#include "slang/ast/symbols/BlockSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {

nonstd::expected<SubroutinePayload, std::string> captureSubroutine(
    const ast::Compilation& compilation, const ast::SubroutineSymbol& subroutine,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Statement&)> statement,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto state = SubroutineSnapshotAccess::capture(compilation, subroutine, maxEntries,
                                                   maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto common = captureSymbolPayload(state->common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto type = declaredType(subroutine.declaredReturnType);
    if (!type)
        return nonstd::make_unexpected(type.error());
    if (type->tag != ReferenceTag::Local || type->domain != RecordDomain::Object || !type->value)
        return nonstd::make_unexpected("subroutine return declaration must have a local identity"s);
    auto lifetime = WireEnum<ast::VariableLifetime>::encode(state->defaultLifetime);
    auto kind = WireEnum<ast::SubroutineKind>::encode(state->subroutineKind);
    auto visibility = WireEnum<ast::Visibility>::encode(state->visibility);
    if (!lifetime || !kind || !visibility)
        return nonstd::make_unexpected("unknown subroutine enum value"s);
    SubroutinePayload result;
    result.common = std::move(*common);
    result.declaredType = ObjectId{type->value};
    result.lifetime = *lifetime;
    result.subroutineKind = *kind;
    result.visibility = *visibility;
    result.outOfBlockIndex = state->outOfBlockIndex;
    result.hasOutputArguments = state->hasOutputArguments;
    auto flags = encodeMethodFlags(state->flags);
    if (!flags)
        return nonstd::make_unexpected("unknown subroutine method flags"s);
    result.flags = *flags;
    auto symbol = [&](const ast::Symbol* native,
                      Reference& ref) -> nonstd::expected<void, std::string> {
        if (native) {
            auto captured = context.symbol(*native);
            if (!captured)
                return nonstd::make_unexpected(captured.error());
            if (captured->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing subroutine symbol identity"s);
            ref = *captured;
        }
        return {};
    };
    for (auto pair :
         {std::pair<const ast::Symbol*, Reference*>{state->returnVariable, &result.returnVariable},
          {state->thisVariable, &result.thisVariable},
          {state->overrides, &result.overrides},
          {state->prototype, &result.prototype}}) {
        auto status = symbol(pair.first, *pair.second);
        if (!status)
            return nonstd::make_unexpected(status.error());
    }
    auto list = [&](const auto& source, auto& target) -> nonstd::expected<void, std::string> {
        for (auto native : source) {
            Reference ref;
            auto status = symbol(native, ref);
            if (!status)
                return nonstd::make_unexpected(status.error());
            target.push_back(ref);
        }
        return {};
    };
    auto status = list(state->arguments, result.arguments);
    if (!status)
        return nonstd::make_unexpected(status.error());
    status = list(state->blocks, result.blocks);
    if (!status)
        return nonstd::make_unexpected(status.error());
    if (state->body) {
        auto body = statement(*state->body);
        if (!body)
            return nonstd::make_unexpected(body.error());
        if (body->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing subroutine body identity"s);
        result.body = *body;
    }
    if (!validateSubroutineState(result, builtins))
        return nonstd::make_unexpected("invalid subroutine references"s);
    return result;
}

nonstd::expected<SubroutineSnapshot, std::string> decodeSubroutineSnapshot(
    const SubroutinePayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Statement*(const Reference&)> statement,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (value.arguments.size() > maxEntries ||
        value.blocks.size() > maxEntries - value.arguments.size() ||
        !validateSubroutineState(value, builtins))
        return nonstd::make_unexpected("invalid subroutine state or list limit"s);
    auto common = restoreSymbolPayload(value.common, context,
                                       maxEntries - value.arguments.size() - value.blocks.size(),
                                       maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    SubroutineSnapshot result;
    result.common = std::move(*common);
    result.defaultLifetime = *WireEnum<ast::VariableLifetime>::decode(value.lifetime);
    result.subroutineKind = *WireEnum<ast::SubroutineKind>::decode(value.subroutineKind);
    result.visibility = *WireEnum<ast::Visibility>::decode(value.visibility);
    result.outOfBlockIndex = value.outOfBlockIndex;
    result.hasOutputArguments = value.hasOutputArguments;
    result.flags = *decodeMethodFlags(value.flags);
    auto symbol = [&]<typename T>(const Reference& ref,
                                  const T*& target) -> nonstd::expected<void, std::string> {
        if (ref.tag != ReferenceTag::Null) {
            auto native = context.symbol(ref);
            target = native ? native->as_if<T>() : nullptr;
            if (!target)
                return nonstd::make_unexpected("missing or incorrect subroutine symbol target"s);
        }
        return {};
    };
    auto status = symbol(value.returnVariable, result.returnVariable);
    if (!status)
        return nonstd::make_unexpected(status.error());
    status = symbol(value.thisVariable, result.thisVariable);
    if (!status)
        return nonstd::make_unexpected(status.error());
    status = symbol(value.overrides, result.overrides);
    if (!status)
        return nonstd::make_unexpected(status.error());
    status = symbol(value.prototype, result.prototype);
    if (!status)
        return nonstd::make_unexpected(status.error());
    auto list =
        [&]<typename T>(const std::vector<Reference>& source,
                        std::vector<const T*>& target) -> nonstd::expected<void, std::string> {
        for (auto ref : source) {
            const T* native = nullptr;
            auto resolved = symbol(ref, native);
            if (!resolved)
                return nonstd::make_unexpected(resolved.error());
            target.push_back(native);
        }
        return {};
    };
    status = list(value.arguments, result.arguments);
    if (!status)
        return nonstd::make_unexpected(status.error());
    status = list(value.blocks, result.blocks);
    if (!status)
        return nonstd::make_unexpected(status.error());
    if (value.body.tag != ReferenceTag::Null) {
        result.body = statement(value.body);
        if (!result.body)
            return nonstd::make_unexpected("missing subroutine body"s);
    }
    return result;
}

} // namespace slang::serialization::detail
