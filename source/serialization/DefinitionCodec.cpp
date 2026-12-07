// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DefinitionCodec.h"

#include "SlcuWireEnums.h"

#include "slang/ast/types/NetType.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
// Subtract each collection independently to avoid overflowing aggregate counts.
bool take(uint64_t& budget, uint64_t size) {
    if (size > budget)
        return false;
    budget -= size;
    return true;
}
} // namespace

nonstd::expected<DefinitionPayload, std::string> captureDefinition(
    const ast::Compilation& compilation, const ast::DefinitionSymbol& definition,
    const DefinitionCaptureContext& context, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto entries = maxEntries;
    auto names = maxNameBytes;
    if (!take(entries, compilation.getAttributes(definition).size()) ||
        !take(entries, definition.parameters.size()) ||
        !take(entries, definition.modports.size()) ||
        !take(entries, definition.bindDirectives.size()) || !take(names, definition.name.size()))
        return nonstd::make_unexpected("definition resource limit exceeded"s);
    for (auto& parameter : definition.parameters) {
        if (!take(entries, parameter.attributes.size()) || !take(names, parameter.name.size()))
            return nonstd::make_unexpected("definition parameter limit exceeded"s);
    }
    for (auto name : definition.modports)
        if (!take(names, name.size()))
            return nonstd::make_unexpected("definition modport name limit exceeded"s);
    for (auto& bind : definition.bindDirectives)
        if (!take(entries, bind.liblist.size()))
            return nonstd::make_unexpected("definition bind limit exceeded"s);

    auto snapshot = DefinitionSnapshotAccess::capture(definition);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    if (!snapshot->parent)
        return nonstd::make_unexpected("missing definition parent scope"s);
    auto common = captureSymbolPayload(SymbolSnapshotAccess::capture(compilation, definition),
                                       context.symbol, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    DefinitionPayload result;
    result.common = std::move(*common);
    auto parent = context.symbol.symbol(snapshot->parent->asSymbol());
    auto netType = context.symbol.symbol(*snapshot->defaultNetType);
    auto library = context.library(*snapshot->sourceLibrary);
    if (!parent || !netType || !library)
        return nonstd::make_unexpected(!parent    ? parent.error()
                                       : !netType ? netType.error()
                                                  : library.error());
    result.parent = *parent;
    result.defaultNetType = *netType;
    result.library = *library;
    if (snapshot->syntaxTree) {
        auto tree = context.tree(*snapshot->syntaxTree);
        if (!tree)
            return nonstd::make_unexpected(tree.error());
        if (tree->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing definition syntax tree identity"s);
        result.syntaxTree = *tree;
    }
    result.index = snapshot->index;
    auto kind = WireEnum<ast::DefinitionKind>::encode(snapshot->kind);
    auto lifetime = WireEnum<ast::VariableLifetime>::encode(snapshot->lifetime);
    auto drive = WireEnum<ast::UnconnectedDrive>::encode(snapshot->unconnectedDrive);
    if (!kind || !lifetime || !drive)
        return nonstd::make_unexpected("invalid definition enum"s);
    result.kind = *kind;
    result.lifetime = *lifetime;
    result.unconnectedDrive = *drive;
    result.cellDefine = snapshot->cellDefine;
    result.hasNonAnsiPorts = snapshot->hasNonAnsiPorts;
    result.timeScale = snapshot->timeScale;
    auto syntax = [&](const syntax::SyntaxNode* node,
                      SyntaxId& target) -> nonstd::expected<void, std::string> {
        if (!node)
            return {};
        auto id = context.symbol.syntax(*node);
        if (!id)
            return nonstd::make_unexpected(id.error());
        if (!id->value)
            return nonstd::make_unexpected("missing definition syntax identity"s);
        target = *id;
        return {};
    };
    if (auto status = syntax(snapshot->portList, result.portList); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = syntax(snapshot->externHeader, result.externHeader); !status)
        return nonstd::make_unexpected(status.error());
    for (auto& parameter : snapshot->parameters) {
        auto payload = captureParameter(parameter, context.symbol, context.expression,
                                        context.builtins, maxEntries, maxNameBytes);
        if (!payload)
            return nonstd::make_unexpected(payload.error());
        result.parameters.push_back(std::move(*payload));
    }
    for (auto& name : snapshot->modports) {
        auto id = context.symbol.string(name);
        if (!id)
            return nonstd::make_unexpected(id.error());
        result.modports.push_back(*id);
    }
    for (auto& bind : snapshot->binds) {
        BindPayload payload;
        for (auto [node, id] :
             {std::pair<const syntax::SyntaxNode*, SyntaxId*>(bind.info.bindSyntax,
                                                              &payload.syntax),
              {bind.info.configRuleSyntax, &payload.configRule},
              {bind.info.configBlockSyntax, &payload.configBlock},
              {bind.info.instantiationDefSyntax, &payload.instantiationDefinition}}) {
            if (auto status = syntax(node, *id); !status)
                return nonstd::make_unexpected(status.error());
        }
        payload.isNewConfigRoot = bind.info.isNewConfigRoot;
        for (auto sourceLibrary : bind.libraries) {
            if (!sourceLibrary)
                return nonstd::make_unexpected("missing bind library"s);
            auto ref = context.library(*sourceLibrary);
            if (!ref)
                return nonstd::make_unexpected(ref.error());
            payload.libraries.push_back(*ref);
        }
        result.binds.push_back(std::move(payload));
    }
    if (!validateDefinitionState(result, context.builtins))
        return nonstd::make_unexpected("invalid definition references"s);
    return result;
}

nonstd::expected<DefinitionRestoreState, std::string> decodeDefinitionSnapshot(
    ast::Compilation& compilation, const DefinitionPayload& value,
    const DefinitionRestoreContext& context, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto entries = maxEntries;
    if (!take(entries, value.common.attributes.size()) || !take(entries, value.parameters.size()) ||
        !take(entries, value.modports.size()) || !take(entries, value.binds.size()))
        return nonstd::make_unexpected("definition resource limit exceeded"s);
    for (auto& parameter : value.parameters)
        if (!take(entries, parameter.attributes.size()))
            return nonstd::make_unexpected("definition parameter limit exceeded"s);
    for (auto& bind : value.binds)
        if (!take(entries, bind.libraries.size()))
            return nonstd::make_unexpected("definition bind limit exceeded"s);
    if (!validateDefinitionState(value, context.builtins))
        return nonstd::make_unexpected("invalid definition state"s);
    auto common = restoreSymbolPayload(value.common, context.symbol, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    maxNameBytes -= common->name.size();
    DefinitionSnapshot snapshot;
    snapshot.name = common->name;
    snapshot.location = common->location;
    snapshot.syntax = common->syntax;
    if (snapshot.syntax && !snapshot.syntax->as_if<syntax::ModuleDeclarationSyntax>())
        return nonstd::make_unexpected("definition syntax kind mismatch"s);
    auto parent = context.symbol.symbol(value.parent);
    auto netType = context.symbol.symbol(value.defaultNetType);
    snapshot.parent = parent ? parent->as_if<ast::Scope>() : nullptr;
    snapshot.defaultNetType = netType ? netType->as_if<ast::NetType>() : nullptr;
    snapshot.sourceLibrary = context.library(value.library);
    if (!snapshot.parent || !snapshot.defaultNetType || !snapshot.sourceLibrary ||
        &snapshot.parent->getCompilation() != &compilation)
        return nonstd::make_unexpected("invalid definition scope net type or library target"s);
    if (value.syntaxTree.tag != ReferenceTag::Null) {
        snapshot.syntaxTree = context.tree(value.syntaxTree);
        if (!snapshot.syntaxTree)
            return nonstd::make_unexpected("missing definition syntax tree"s);
    }
    snapshot.index = value.index;
    snapshot.kind = *WireEnum<ast::DefinitionKind>::decode(value.kind);
    snapshot.lifetime = *WireEnum<ast::VariableLifetime>::decode(value.lifetime);
    snapshot.unconnectedDrive = *WireEnum<ast::UnconnectedDrive>::decode(value.unconnectedDrive);
    snapshot.cellDefine = value.cellDefine;
    snapshot.hasNonAnsiPorts = value.hasNonAnsiPorts;
    snapshot.timeScale = value.timeScale;
    if (value.portList.value) {
        auto node = context.symbol.syntax(value.portList);
        if (!node || !(snapshot.portList = node->as_if<syntax::PortListSyntax>()))
            return nonstd::make_unexpected("definition port list syntax kind mismatch"s);
    }
    if (value.externHeader.value) {
        auto node = context.symbol.syntax(value.externHeader);
        if (!node || !(snapshot.externHeader = node->as_if<syntax::ModuleHeaderSyntax>()))
            return nonstd::make_unexpected("definition extern header syntax kind mismatch"s);
    }
    for (auto& parameter : value.parameters) {
        auto restored = restoreParameter(parameter, context.symbol, context.expression,
                                         context.builtins, maxEntries, maxNameBytes);
        if (!restored)
            return nonstd::make_unexpected(restored.error());
        maxNameBytes -= restored->name.size();
        snapshot.parameters.push_back(std::move(*restored));
    }
    for (auto id : value.modports) {
        auto name = context.symbol.string(id);
        if (!name)
            return nonstd::make_unexpected(name.error());
        if (!take(maxNameBytes, name->size()) ||
            (!snapshot.modports.empty() && snapshot.modports.back() >= *name))
            return nonstd::make_unexpected("definition modport order or name limit invalid"s);
        snapshot.modports.emplace_back(*name);
    }
    for (auto& bind : value.binds) {
        DefinitionSnapshot::Bind restored;
        auto node = context.symbol.syntax(bind.syntax);
        if (!node || !(restored.info.bindSyntax = node->as_if<syntax::BindDirectiveSyntax>()))
            return nonstd::make_unexpected("definition bind syntax kind mismatch"s);
        for (auto [id, target] :
             {std::pair(bind.configRule, &restored.info.configRuleSyntax),
              {bind.configBlock, &restored.info.configBlockSyntax},
              {bind.instantiationDefinition, &restored.info.instantiationDefSyntax}}) {
            if (id.value) {
                *target = context.symbol.syntax(id);
                if (!*target)
                    return nonstd::make_unexpected("missing bind configuration syntax"s);
            }
        }
        restored.info.isNewConfigRoot = bind.isNewConfigRoot;
        if ((restored.info.configRuleSyntax &&
             !restored.info.configRuleSyntax->as_if<syntax::ConfigRuleSyntax>()) ||
            (restored.info.configBlockSyntax &&
             !restored.info.configBlockSyntax->as_if<syntax::ConfigDeclarationSyntax>()))
            return nonstd::make_unexpected("bind configuration syntax kind mismatch"s);
        if (auto definition = restored.info.instantiationDefSyntax;
            definition && !definition->as_if<syntax::ModuleDeclarationSyntax>() &&
            definition->kind != syntax::SyntaxKind::UdpDeclaration)
            return nonstd::make_unexpected("bind definition syntax kind mismatch"s);
        for (auto ref : bind.libraries) {
            auto library = context.library(ref);
            if (!library)
                return nonstd::make_unexpected("missing bind library"s);
            restored.libraries.push_back(library);
        }
        snapshot.binds.push_back(std::move(restored));
    }
    return DefinitionRestoreState{std::move(*common), std::move(snapshot)};
}

nonstd::expected<void, std::string> restoreDefinition(ast::Compilation& compilation,
                                                      ast::DefinitionSymbol& target,
                                                      const DefinitionPayload& value,
                                                      const DefinitionRestoreContext& context,
                                                      uint64_t maxEntries, uint64_t maxNameBytes) {
    auto state = decodeDefinitionSnapshot(compilation, value, context, maxEntries, maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto restored = DefinitionSnapshotAccess::restore(compilation, target, state->definition);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    return SymbolSnapshotAccess::restore(compilation, target, state->common);
}

nonstd::expected<std::unique_ptr<ast::DefinitionSymbol>, std::string> restoreDefinition(
    ast::Compilation& compilation, const DefinitionPayload& value,
    const DefinitionRestoreContext& context, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto state = decodeDefinitionSnapshot(compilation, value, context, maxEntries, maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto definition = DefinitionSnapshotAccess::restore(compilation, state->definition);
    if (!definition)
        return nonstd::make_unexpected(definition.error());
    auto restored = SymbolSnapshotAccess::restore(compilation, **definition, state->common);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    return std::move(*definition);
}

} // namespace slang::serialization::detail
