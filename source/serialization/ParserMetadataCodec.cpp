// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ParserMetadataCodec.h"

#include "SlcuWireEnums.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
using namespace parsing;
using namespace syntax;

nonstd::expected<ParserMetadataPayload, std::string> captureParserMetadata(
    const ParserMetadata& metadata,
    function_ref<nonstd::expected<SyntaxId, std::string>(const SyntaxNode&)> internSyntax,
    function_ref<nonstd::expected<TokenId, std::string>(Token)> internToken) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    ParserMetadataPayload result;
    for (auto& [node, state] : metadata.nodeMeta) {
        if (!node)
            return fail("null parser node metadata");
        auto id = internSyntax(*node);
        if (!id)
            return fail(id.error());
        auto net = WireEnum<TokenKind>::encode(state.defaultNetType);
        auto drive = WireEnum<TokenKind>::encode(state.unconnectedDrive);
        if (!net || !drive)
            return fail("unknown parser metadata token kind");
        result.nodeMeta.push_back({*id, *net, *drive, state.cellDefine, state.timeScale});
    }
    auto copy = [&](const auto& nodes, auto& ids) -> nonstd::expected<void, std::string> {
        for (auto node : nodes) {
            if (!node)
                return fail("null parser metadata reference");
            auto id = internSyntax(*node);
            if (!id)
                return fail(id.error());
            ids.push_back(*id);
        }
        return {};
    };
    if (auto ok = copy(metadata.decls, result.decls); !ok)
        return fail(ok.error());
    if (auto ok = copy(metadata.refs, result.refs); !ok)
        return fail(ok.error());
    if (auto ok = copy(metadata.enumTypes, result.enumTypes); !ok)
        return fail(ok.error());
    auto eof = internToken(metadata.eofToken);
    if (!eof)
        return fail(eof.error());
    result.eofToken = *eof;
    result.hasDefparams = metadata.hasDefparams;
    result.hasBindDirectives = metadata.hasBindDirectives;
    return result;
}

nonstd::expected<void, std::string> validateParserMetadata(
    const ParserMetadataPayload& value,
    function_ref<std::optional<SyntaxKind>(SyntaxId)> syntaxKind,
    function_ref<std::optional<TokenKind>(TokenId)> tokenKind, uint64_t maxItems) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    for (auto count : {value.nodeMeta.size(), value.decls.size(), value.refs.size(),
                       value.enumTypes.size(), size_t(1)}) {
        if (count > maxItems)
            return fail("parser metadata item limit exceeded");
        maxItems -= count;
    }
    auto kind = [&](SyntaxId id) { return id.value ? syntaxKind(id) : std::nullopt; };
    for (auto& node : value.nodeMeta) {
        auto k = kind(node.syntax);
        if (!k || !ModuleDeclarationSyntax::isKind(*k))
            return fail("invalid parser module metadata reference");
        if (!WireEnum<TokenKind>::decode(node.defaultNetType) ||
            !WireEnum<TokenKind>::decode(node.unconnectedDrive))
            return fail("unknown parser metadata token kind");
        if (node.timeScale) {
            for (auto scale : {node.timeScale->base, node.timeScale->precision}) {
                if (!WireEnum<TimeUnit>::encode(scale.unit) ||
                    (scale.magnitude != TimeScaleMagnitude::One &&
                     scale.magnitude != TimeScaleMagnitude::Ten &&
                     scale.magnitude != TimeScaleMagnitude::Hundred))
                    return fail("invalid parser metadata time scale");
            }
        }
    }
    for (auto id : value.decls) {
        auto k = kind(id);
        if (k != SyntaxKind::ClassDeclaration && k != SyntaxKind::CheckerDeclaration)
            return fail("invalid parser declaration metadata reference");
    }
    for (auto id : value.refs) {
        auto k = kind(id);
        if (k != SyntaxKind::HierarchyInstantiation && k != SyntaxKind::CheckerInstantiation &&
            k != SyntaxKind::IdentifierName && k != SyntaxKind::PackageImportDeclaration &&
            k != SyntaxKind::VirtualInterfaceType)
            return fail("invalid parser dependency metadata reference");
    }
    for (auto id : value.enumTypes) {
        if (kind(id) != SyntaxKind::EnumType)
            return fail("invalid parser enum metadata reference");
    }
    auto eof = value.eofToken.value ? tokenKind(value.eofToken) : std::nullopt;
    if (eof != TokenKind::Unknown && eof != TokenKind::EndOfFile)
        return fail("invalid parser EOF metadata reference");
    return {};
}

nonstd::expected<ParserMetadata, std::string> restoreParserMetadata(
    const ParserMetadataPayload& value, function_ref<SyntaxNode*(SyntaxId)> resolveSyntax,
    function_ref<std::optional<Token>(TokenId)> resolveToken, uint64_t maxItems) {
    auto valid = validateParserMetadata(
        value,
        [&](SyntaxId id) -> std::optional<SyntaxKind> {
            auto node = resolveSyntax(id);
            return node ? std::optional(node->kind) : std::nullopt;
        },
        [&](TokenId id) -> std::optional<TokenKind> {
            auto token = resolveToken(id);
            return token ? std::optional(token->kind) : std::nullopt;
        },
        maxItems);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    ParserMetadata result;
    for (auto& node : value.nodeMeta) {
        result.nodeMeta.emplace_back(
            &resolveSyntax(node.syntax)->as<ModuleDeclarationSyntax>(),
            ParserMetadata::Node{*WireEnum<TokenKind>::decode(node.defaultNetType),
                                 *WireEnum<TokenKind>::decode(node.unconnectedDrive),
                                 node.cellDefine, node.timeScale});
    }
    for (auto id : value.decls)
        result.decls.push_back(resolveSyntax(id));
    for (auto id : value.refs)
        result.refs.push_back(resolveSyntax(id));
    for (auto id : value.enumTypes)
        result.enumTypes.push_back(&resolveSyntax(id)->as<EnumTypeSyntax>());
    result.eofToken = *resolveToken(value.eofToken);
    result.hasDefparams = value.hasDefparams;
    result.hasBindDirectives = value.hasBindDirectives;
    return result;
}

} // namespace slang::serialization::detail
