// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ValueSymbolCodec.h"

#include "slang/ast/symbols/PortSymbols.h"

namespace slang::serialization::detail {

nonstd::expected<std::vector<Reference>, std::string> captureValuePortBackrefs(
    const ast::ValueSymbol& value,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> symbol,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    uint64_t remaining = maxEntries;
    for (auto port = value.getFirstPortBackref(); port; port = port->getNextBackreference()) {
        if (!remaining)
            return nonstd::make_unexpected("value port backreference limit exceeded"s);
        remaining--;
    }
    std::vector<Reference> result;
    for (auto port = value.getFirstPortBackref(); port; port = port->getNextBackreference()) {
        auto ref = symbol(*port->port);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        if (!validateReference(*ref, RecordDomain::Object, false, builtins))
            return nonstd::make_unexpected("invalid value port reference"s);
        result.push_back(*ref);
    }
    return result;
}

nonstd::expected<void, std::string> restoreValuePortBackrefs(
    ast::Compilation& compilation, ast::ValueSymbol& value, std::span<const Reference> refs,
    function_ref<const ast::Symbol*(const Reference&)> symbol,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    if (compilation.isFrozen() || value.getFirstPortBackref() || refs.size() > maxEntries)
        return nonstd::make_unexpected("invalid value port restore target or limit"s);
    auto scope = value.getParentScope();
    if ((!refs.empty() && !scope) || (scope && &scope->getCompilation() != &compilation))
        return nonstd::make_unexpected("missing or foreign value scope"s);
    std::vector<const ast::PortSymbol*> ports;
    for (auto& ref : refs) {
        if (!validateReference(ref, RecordDomain::Object, false, builtins))
            return nonstd::make_unexpected("invalid value port reference"s);
        auto target = symbol(ref);
        if (!target || target->kind != ast::SymbolKind::Port)
            return nonstd::make_unexpected("value backreference target is not a port"s);
        auto parent = target->getParentScope();
        if (!parent || &parent->getCompilation() != &compilation)
            return nonstd::make_unexpected("foreign or unparented value port"s);
        ports.push_back(&target->as<ast::PortSymbol>());
    }
    for (auto it = ports.rbegin(); it != ports.rend(); ++it)
        value.addPortBackref(**it);
    return {};
}

} // namespace slang::serialization::detail
