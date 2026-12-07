// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ImportSnapshot.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"

namespace slang::serialization::detail {

nonstd::expected<ImportSnapshot, std::string> ImportSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::Symbol& symbol) {
    ImportSnapshot result;
    if (symbol.kind == ast::SymbolKind::ExplicitImport) {
        auto& value = symbol.as<ast::ExplicitImportSymbol>();
        result.packageName = value.packageName;
        result.importName = value.importName;
        result.initialized = value.initialized;
        result.package = value.package_;
        result.imported = value.import;
    }
    else if (symbol.kind == ast::SymbolKind::WildcardImport) {
        auto& value = symbol.as<ast::WildcardImportSymbol>();
        result.packageName = value.packageName;
        result.initialized = value.package.has_value();
        result.package = value.package.value_or(nullptr);
    }
    else {
        return nonstd::make_unexpected("symbol is not an import"s);
    }
    result.common = SymbolSnapshotAccess::capture(compilation, symbol);
    return result;
}

nonstd::expected<void, std::string> ImportSnapshotAccess::restore(ast::Compilation& compilation,
                                                                  ast::Symbol& target,
                                                                  const ImportSnapshot& snapshot) {
    bool explicitImport = snapshot.common.kind == ast::SymbolKind::ExplicitImport;
    if (compilation.isFrozen() ||
        (!explicitImport && snapshot.common.kind != ast::SymbolKind::WildcardImport) ||
        (!snapshot.initialized && (snapshot.package || snapshot.imported)) ||
        (snapshot.imported && !snapshot.package) ||
        (!explicitImport && (!snapshot.importName.empty() || snapshot.imported)) ||
        (snapshot.package && &snapshot.package->getCompilation() != &compilation))
        return nonstd::make_unexpected("invalid import snapshot"s);
    if (snapshot.imported) {
        auto parent = snapshot.imported->getParentScope();
        if (parent && &parent->getCompilation() != &compilation)
            return nonstd::make_unexpected("foreign imported symbol"s);
        if (auto scope = snapshot.imported->as_if<ast::Scope>();
            scope && &scope->getCompilation() != &compilation)
            return nonstd::make_unexpected("foreign imported scope"s);
    }
    if (target.kind != snapshot.common.kind || target.getParentScope())
        return nonstd::make_unexpected("incompatible import restore target"s);
    if (explicitImport) {
        auto& symbol = target.as<ast::ExplicitImportSymbol>();
        if (symbol.initialized || symbol.package_ || symbol.import || !symbol.packageName.empty() ||
            !symbol.importName.empty())
            return nonstd::make_unexpected("occupied explicit import restore target"s);
    }
    else {
        auto& symbol = target.as<ast::WildcardImportSymbol>();
        if (symbol.package.has_value() || !symbol.packageName.empty())
            return nonstd::make_unexpected("occupied wildcard import restore target"s);
    }
    auto common = SymbolSnapshotAccess::restore(compilation, target, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto copyString = [&](std::string_view text) {
        auto chars = compilation.copyFrom(std::span<const char>(text.data(), text.size()));
        return std::string_view(chars.data(), chars.size());
    };
    auto packageName = copyString(snapshot.packageName);
    if (explicitImport) {
        auto symbol = &target.as<ast::ExplicitImportSymbol>();
        symbol->packageName = packageName;
        symbol->importName = copyString(snapshot.importName);
        symbol->initialized = snapshot.initialized;
        symbol->package_ = snapshot.package;
        symbol->import = snapshot.imported;
    }
    else {
        auto symbol = &target.as<ast::WildcardImportSymbol>();
        symbol->packageName = packageName;
        if (snapshot.initialized)
            symbol->package = snapshot.package;
    }
    return {};
}

nonstd::expected<ast::Symbol*, std::string> ImportSnapshotAccess::restore(
    ast::Compilation& compilation, const ImportSnapshot& snapshot) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore import into frozen compilation"s);
    ast::Symbol* symbol;
    if (snapshot.common.kind == ast::SymbolKind::ExplicitImport)
        symbol = compilation.emplace<ast::ExplicitImportSymbol>("", "", SourceLocation{});
    else if (snapshot.common.kind == ast::SymbolKind::WildcardImport)
        symbol = compilation.emplace<ast::WildcardImportSymbol>("", SourceLocation{});
    else
        return nonstd::make_unexpected("invalid import symbol kind"s);
    auto result = restore(compilation, *symbol, snapshot);
    if (!result)
        return nonstd::make_unexpected(result.error());
    return symbol;
}

} // namespace slang::serialization::detail
