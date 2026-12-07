// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationSyntaxCodec.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
bool charge(uint64_t& budget, size_t count) {
    if (count > budget)
        return false;
    budget -= count;
    return true;
}
template<typename T>
bool checkEntries(const T& value, uint64_t budget) {
    return charge(budget, value.externDefinitions.size()) &&
           charge(budget, value.outOfBlockDeclarations.size()) &&
           charge(budget, value.referenceUsage.size());
}
auto scopeKey(const Reference& ref) {
    return std::tuple{uint8_t(ref.tag), uint8_t(ref.domain), ref.value};
}
} // namespace

nonstd::expected<CompilationSyntaxPayload, std::string> captureCompilationSyntax(
    const CompilationSyntaxSnapshot& snapshot, const CompilationSyntaxCaptureContext& context,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (!checkEntries(snapshot, maxEntries))
        return fail("compilation syntax entry limit exceeded");
    auto scope = [&](const ast::Scope* native) -> nonstd::expected<Reference, std::string> {
        if (!native)
            return fail("missing compilation syntax scope");
        return context.scope.symbol(native->asSymbol());
    };
    auto syntax = [&](const syntax::SyntaxNode* node) -> nonstd::expected<SyntaxId, std::string> {
        if (!node)
            return fail("missing compilation syntax node");
        return context.syntax(*node);
    };
    auto name = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
        if (!charge(maxNameBytes, text.size()))
            return fail("compilation syntax name byte limit exceeded");
        return context.scope.string(text);
    };
    CompilationSyntaxPayload result;
    std::vector<std::pair<size_t, Reference>> order;
    for (size_t i = 0; i < snapshot.externDefinitions.size(); i++) {
        auto ref = scope(snapshot.externDefinitions[i].scope);
        if (!ref)
            return fail(ref.error());
        order.emplace_back(i, *ref);
    }
    std::ranges::sort(order, [&](const auto& a, const auto& b) {
        return std::tuple{snapshot.externDefinitions[a.first].name, scopeKey(a.second)} <
               std::tuple{snapshot.externDefinitions[b.first].name, scopeKey(b.second)};
    });
    for (auto [index, ref] : order) {
        auto& entry = snapshot.externDefinitions[index];
        auto text = name(entry.name);
        auto node = syntax(entry.syntax);
        if (!text || !node)
            return fail(!text ? text.error() : node.error());
        result.externDefinitions.push_back({*text, ref, *node});
    }
    order.clear();
    for (size_t i = 0; i < snapshot.outOfBlockDeclarations.size(); i++) {
        auto ref = scope(snapshot.outOfBlockDeclarations[i].scope);
        if (!ref)
            return fail(ref.error());
        order.emplace_back(i, *ref);
    }
    std::ranges::sort(order, [&](const auto& a, const auto& b) {
        auto& left = snapshot.outOfBlockDeclarations[a.first];
        auto& right = snapshot.outOfBlockDeclarations[b.first];
        return std::tuple{left.className, left.declName, scopeKey(a.second)} <
               std::tuple{right.className, right.declName, scopeKey(b.second)};
    });
    for (auto [index, ref] : order) {
        auto& entry = snapshot.outOfBlockDeclarations[index];
        auto className = name(entry.className);
        auto declName = name(entry.declName);
        auto node = syntax(entry.syntax);
        auto scopedName = syntax(entry.name);
        if (!className || !declName || !node || !scopedName)
            return fail(!className  ? className.error()
                        : !declName ? declName.error()
                        : !node     ? node.error()
                                    : scopedName.error());
        result.outOfBlockDeclarations.push_back(
            {*className, *declName, ref, *node, *scopedName, uint32_t(entry.index), entry.used});
    }
    for (auto& entry : snapshot.referenceUsage) {
        auto node = syntax(entry.syntax);
        if (!node)
            return fail(node.error());
        result.referenceUsage.push_back({*node, entry.read, entry.written});
    }
    std::ranges::sort(result.referenceUsage, {},
                      [](const auto& entry) { return entry.syntax.value; });
    if (!validateCompilationSyntaxState(result, context.scope.builtins))
        return fail("invalid captured compilation syntax state");
    return result;
}

nonstd::expected<CompilationSyntaxSnapshot, std::string> decodeCompilationSyntax(
    const ast::Compilation& compilation, const CompilationSyntaxPayload& value,
    const CompilationSyntaxRestoreContext& context, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (!checkEntries(value, maxEntries) ||
        !validateCompilationSyntaxState(value, context.scope.builtins))
        return fail("invalid compilation syntax state or limits");
    auto scope = [&](const Reference& ref) -> const ast::Scope* {
        auto symbol = context.scope.symbol(ref);
        auto native = symbol ? symbol->as_if<ast::Scope>() : nullptr;
        return native && &native->getCompilation() == &compilation ? native : nullptr;
    };
    auto name = [&](StringId id) -> nonstd::expected<std::string, std::string> {
        auto text = context.scope.string(id);
        if (!text)
            return fail(text.error());
        if (!charge(maxNameBytes, text->size()))
            return fail("compilation syntax name byte limit exceeded");
        return std::string(*text);
    };
    CompilationSyntaxSnapshot result;
    for (auto& entry : value.externDefinitions) {
        auto text = name(entry.name);
        if (!text)
            return fail(text.error());
        auto parent = scope(entry.scope);
        auto node = context.syntax(entry.syntax);
        if (!parent || !node ||
            (node->kind != syntax::SyntaxKind::ExternModuleDecl &&
             node->kind != syntax::SyntaxKind::ExternUdpDecl))
            return fail("invalid extern definition scope or syntax");
        result.externDefinitions.push_back({std::move(*text), parent, node});
    }
    for (auto& entry : value.outOfBlockDeclarations) {
        auto className = name(entry.className);
        auto declName = name(entry.declName);
        if (!className || !declName)
            return fail(!className ? className.error() : declName.error());
        auto parent = scope(entry.scope);
        auto node = context.syntax(entry.syntax);
        auto nameNode = context.syntax(entry.name);
        auto scoped = nameNode ? nameNode->as_if<syntax::ScopedNameSyntax>() : nullptr;
        if (!parent || !node || !scoped)
            return fail("invalid out-of-block declaration scope or syntax");
        result.outOfBlockDeclarations.push_back({std::move(*className), std::move(*declName),
                                                 parent, node, scoped,
                                                 ast::SymbolIndex(entry.index), entry.used});
    }
    for (auto& entry : value.referenceUsage) {
        auto node = context.syntax(entry.syntax);
        if (!node)
            return fail("missing reference usage syntax");
        result.referenceUsage.push_back({node, entry.read, entry.written});
    }
    return result;
}

} // namespace slang::serialization::detail
