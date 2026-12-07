// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ImportCodec.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"

namespace slang::serialization::detail {

nonstd::expected<ImportPayload, std::string> captureImport(
    const ast::Compilation& compilation, const ast::Symbol& symbol,
    const SymbolCaptureContext& context, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes, uint64_t maxTextBytes) {
    if (compilation.getAttributes(symbol).size() > maxAttributes)
        return nonstd::make_unexpected("import attribute limit exceeded"s);
    std::string_view packageName, importName;
    if (symbol.kind == ast::SymbolKind::ExplicitImport) {
        auto& value = symbol.as<ast::ExplicitImportSymbol>();
        packageName = value.packageName;
        importName = value.importName;
    }
    else if (symbol.kind == ast::SymbolKind::WildcardImport)
        packageName = symbol.as<ast::WildcardImportSymbol>().packageName;
    else
        return nonstd::make_unexpected("symbol is not an import"s);
    for (auto text : {symbol.name, packageName, importName}) {
        if (text.size() > maxTextBytes)
            return nonstd::make_unexpected("import text limit exceeded"s);
        maxTextBytes -= text.size();
    }
    auto snapshot = ImportSnapshotAccess::capture(compilation, symbol);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->common, context, maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ImportPayload result;
    result.common = std::move(*common);
    result.initialized = snapshot->initialized;
    auto package = context.string(packageName);
    if (!package)
        return nonstd::make_unexpected(package.error());
    result.packageName = *package;
    if (symbol.kind == ast::SymbolKind::ExplicitImport) {
        auto imported = context.string(importName);
        if (!imported)
            return nonstd::make_unexpected(imported.error());
        result.importName = *imported;
    }
    for (auto [native, ref] :
         {std::pair(static_cast<const ast::Symbol*>(snapshot->package), &result.package),
          std::pair(snapshot->imported, &result.imported)}) {
        if (native) {
            auto identity = context.symbol(*native);
            if (!identity)
                return nonstd::make_unexpected(identity.error());
            if (identity->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing cached import identity"s);
            *ref = *identity;
        }
    }
    if (!validateImportState(result, builtins))
        return nonstd::make_unexpected("invalid import capture state"s);
    return result;
}

nonstd::expected<ImportSnapshot, std::string> decodeImportSnapshot(
    const ImportPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxTextBytes) {
    if (!validateImportState(value, builtins))
        return nonstd::make_unexpected("invalid import restore state"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxTextBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    maxTextBytes -= common->name.size();
    ImportSnapshot snapshot;
    snapshot.common = std::move(*common);
    snapshot.initialized = value.initialized;
    for (auto [id, output] : {std::pair(value.packageName, &snapshot.packageName),
                              std::pair(value.importName, &snapshot.importName)}) {
        if (id.value) {
            auto text = context.string(id);
            if (!text)
                return nonstd::make_unexpected(text.error());
            if (text->size() > maxTextBytes)
                return nonstd::make_unexpected("import text limit exceeded"s);
            maxTextBytes -= text->size();
            *output = *text;
        }
    }
    if (value.package.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.package);
        if (!symbol || !(snapshot.package = symbol->as_if<ast::PackageSymbol>()))
            return nonstd::make_unexpected("cached import package is not a package"s);
    }
    if (value.imported.tag != ReferenceTag::Null) {
        snapshot.imported = context.symbol(value.imported);
        if (!snapshot.imported)
            return nonstd::make_unexpected("missing cached imported symbol"s);
    }
    return snapshot;
}

nonstd::expected<ast::Symbol*, std::string> restoreImport(
    ast::Compilation& compilation, const ImportPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxTextBytes) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore into frozen compilation"s);
    auto snapshot = decodeImportSnapshot(value, context, builtins, maxAttributes, maxTextBytes);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    return ImportSnapshotAccess::restore(compilation, *snapshot);
}

} // namespace slang::serialization::detail
