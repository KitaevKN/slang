// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PackageCodec.h"

#include "SlcuWireEnums.h"

#include "slang/ast/types/NetType.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
nonstd::expected<PackagePayload, std::string> capturePackage(
    const ast::Compilation& compilation, const ast::PackageSymbol& package,
    const SymbolCaptureContext& context, std::span<const BuiltinReference> builtins,
    uint64_t maxEntries, uint64_t maxTextBytes) {
    auto snapshot = PackageSnapshotAccess::capture(compilation, package, maxEntries, maxTextBytes);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->common, context, maxEntries, maxTextBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto net = context.symbol(*snapshot->defaultNetType);
    if (!net)
        return nonstd::make_unexpected(net.error());
    auto lifetime = WireEnum<ast::VariableLifetime>::encode(snapshot->defaultLifetime);
    if (!lifetime)
        return nonstd::make_unexpected("invalid package lifetime"s);
    PackagePayload result;
    result.common = std::move(*common);
    result.defaultNetType = *net;
    result.lifetime = *lifetime;
    result.timeScale = snapshot->timeScale;
    result.hasExportAll = snapshot->hasExportAll;
    result.usesTimeScale = snapshot->usesTimeScale;
    if (snapshot->exports) {
        result.exports.emplace();
        auto& saved = *snapshot->exports;
        auto& data = *result.exports;
        data.resolved = saved.resolved;
        for (auto node : saved.declarations) {
            if (!node)
                return nonstd::make_unexpected("missing export declaration"s);
            auto id = context.syntax(*node);
            if (!id)
                return nonstd::make_unexpected(id.error());
            data.declarations.push_back(*id);
        }
        for (bool wildcard : {false, true}) {
            auto& names = wildcard ? saved.wildcardPackages : saved.explicitSymbols;
            if (!names)
                continue;
            auto& output = wildcard ? data.wildcardPackages : data.explicitSymbols;
            output.emplace();
            for (auto& [name, symbol] : *names) {
                auto id = context.string(name);
                if (!id)
                    return nonstd::make_unexpected(id.error());
                auto ref = context.symbol(*symbol);
                if (!ref)
                    return nonstd::make_unexpected(ref.error());
                output->push_back({*id, *ref});
            }
        }
    }
    if (!validatePackageState(result, builtins))
        return nonstd::make_unexpected("invalid package capture state"s);
    return result;
}
nonstd::expected<PackageSnapshot, std::string> decodePackageSnapshot(
    const PackagePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxTextBytes) {
    if (!validatePackageState(value, builtins))
        return nonstd::make_unexpected("invalid package restore state"s);
    uint64_t entries = maxEntries;
    auto take = [&](size_t count) {
        if (count > entries)
            return false;
        entries -= count;
        return true;
    };
    if (!take(value.common.attributes.size()))
        return nonstd::make_unexpected("package attribute limit exceeded"s);
    if (value.exports) {
        auto& data = *value.exports;
        if (!take(data.declarations.size()) ||
            (data.explicitSymbols && !take(data.explicitSymbols->size())) ||
            (data.wildcardPackages && !take(data.wildcardPackages->size())))
            return nonstd::make_unexpected("package export entry limit exceeded"s);
    }
    auto common = restoreSymbolPayload(value.common, context, maxEntries, maxTextBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    PackageSnapshot snapshot;
    snapshot.common = std::move(*common);
    auto net = context.symbol(value.defaultNetType);
    if (!net || !(snapshot.defaultNetType = net->as_if<ast::NetType>()))
        return nonstd::make_unexpected("package default net type is not a net type"s);
    snapshot.defaultLifetime = *WireEnum<ast::VariableLifetime>::decode(value.lifetime);
    snapshot.timeScale = value.timeScale;
    snapshot.hasExportAll = value.hasExportAll;
    snapshot.usesTimeScale = value.usesTimeScale;
    uint64_t textBytes = maxTextBytes - snapshot.common.name.size();
    if (value.exports) {
        snapshot.exports.emplace();
        auto& saved = *value.exports;
        auto& data = *snapshot.exports;
        data.resolved = saved.resolved;
        for (auto id : saved.declarations) {
            auto node = context.syntax(id);
            auto declaration = node ? node->as_if<syntax::PackageImportItemSyntax>() : nullptr;
            if (!declaration)
                return nonstd::make_unexpected("package export syntax kind mismatch"s);
            data.declarations.push_back(declaration);
        }
        for (bool wildcard : {false, true}) {
            auto& names = wildcard ? saved.wildcardPackages : saved.explicitSymbols;
            if (!names)
                continue;
            auto& output = wildcard ? data.wildcardPackages : data.explicitSymbols;
            output.emplace();
            for (auto& entry : *names) {
                auto name = context.string(entry.name);
                if (!name)
                    return nonstd::make_unexpected(name.error());
                if (name->size() > textBytes)
                    return nonstd::make_unexpected("package export text limit exceeded"s);
                textBytes -= name->size();
                auto symbol = context.symbol(entry.symbol);
                if (!symbol)
                    return nonstd::make_unexpected("missing package export target"s);
                output->emplace_back(*name, symbol);
            }
        }
    }
    return snapshot;
}
nonstd::expected<ast::PackageSymbol*, std::string> restorePackage(
    ast::Compilation& compilation, const PackagePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxTextBytes) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore into frozen compilation"s);
    auto snapshot = decodePackageSnapshot(value, context, builtins, maxEntries, maxTextBytes);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    return PackageSnapshotAccess::restore(compilation, *snapshot, maxEntries, maxTextBytes);
}

} // namespace slang::serialization::detail
