// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PortCodec.h"

#include "SlcuWireEnums.h"

#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
nonstd::expected<PortPayload, std::string> capturePort(
    const ast::Compilation& compilation, const ast::PortSymbol& port,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> expression,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (port.name.size() > maxNameBytes || compilation.getAttributes(port).size() > maxAttributes)
        return nonstd::make_unexpected("port capture limit exceeded"s);
    auto state = PortSnapshotAccess::capture(compilation, port);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto common = captureSymbolPayload(state->common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    PortPayload result;
    result.common = std::move(*common);
    result.direction = *WireEnum<ast::ArgumentDirection>::encode(state->direction);
    result.flags = uint32_t(state->isNullPort) | (uint32_t(state->isAnsiPort) << 1);
    for (auto [symbol, output] :
         {std::pair(state->internalSymbol, &result.internalSymbol),
          std::pair(static_cast<const ast::Symbol*>(state->type), &result.type)}) {
        if (symbol) {
            auto ref = context.symbol(*symbol);
            if (!ref)
                return nonstd::make_unexpected(ref.error());
            if (ref->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing port symbol identity"s);
            *output = *ref;
        }
    }
    for (auto [expr, output] : {std::pair(state->initializer, &result.initializer),
                                std::pair(state->internalExpr, &result.internalExpr)}) {
        if (expr) {
            auto ref = expression(*expr);
            if (!ref)
                return nonstd::make_unexpected(ref.error());
            if (ref->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing port expression identity"s);
            *output = *ref;
        }
    }
    for (auto [location, output] : {std::pair(state->externalLoc, &result.externalLoc),
                                    std::pair(state->initializerLoc, &result.initializerLoc)}) {
        auto id = context.location(location);
        if (!id)
            return nonstd::make_unexpected(id.error());
        *output = *id;
    }
    if (state->initializerSyntax) {
        auto id = context.syntax(*state->initializerSyntax);
        if (!id)
            return nonstd::make_unexpected(id.error());
        if (!id->value)
            return nonstd::make_unexpected("missing port initializer syntax identity"s);
        result.initializerSyntax = *id;
    }
    if (!validatePortState(result, builtins))
        return nonstd::make_unexpected("invalid port capture state"s);
    return result;
}

nonstd::expected<PortSnapshot, std::string> decodePortSnapshot(
    const PortPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> expression,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (!validatePortState(value, builtins))
        return nonstd::make_unexpected("invalid port restore state"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    PortSnapshot result;
    result.common = std::move(*common);
    result.direction = *WireEnum<ast::ArgumentDirection>::decode(value.direction);
    result.isNullPort = (value.flags & 1) != 0;
    result.isAnsiPort = (value.flags & 2) != 0;
    if (value.internalSymbol.tag != ReferenceTag::Null) {
        result.internalSymbol = context.symbol(value.internalSymbol);
        if (!result.internalSymbol || !result.internalSymbol->isValue())
            return nonstd::make_unexpected("port internal symbol is not a value"s);
    }
    if (value.type.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.type);
        result.type = symbol ? symbol->as_if<ast::Type>() : nullptr;
        if (!result.type)
            return nonstd::make_unexpected("port cached type is not a type"s);
    }
    for (auto [ref, output] : {std::pair(value.initializer, &result.initializer),
                               std::pair(value.internalExpr, &result.internalExpr)}) {
        if (ref.tag != ReferenceTag::Null) {
            *output = expression(ref);
            if (!*output)
                return nonstd::make_unexpected("missing cached port expression"s);
        }
    }
    for (auto [id, output] : {std::pair(value.externalLoc, &result.externalLoc),
                              std::pair(value.initializerLoc, &result.initializerLoc)}) {
        auto location = context.location(id);
        if (!location)
            return nonstd::make_unexpected(location.error());
        *output = *location;
    }
    if (value.initializerSyntax.value) {
        auto node = context.syntax(value.initializerSyntax);
        result.initializerSyntax = node ? node->as_if<syntax::ExpressionSyntax>() : nullptr;
        if (!result.initializerSyntax)
            return nonstd::make_unexpected("port initializer syntax is not an expression"s);
    }
    return result;
}
} // namespace slang::serialization::detail
