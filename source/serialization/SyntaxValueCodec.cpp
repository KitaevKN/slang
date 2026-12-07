// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxValueCodec.h"

#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
using namespace syntax;

nonstd::expected<SyntaxPayload, std::string> encodeSyntaxValue(
    const SyntaxSnapshot& snapshot,
    function_ref<nonstd::expected<SyntaxId, std::string>(const SyntaxNode&)> internSyntax,
    function_ref<nonstd::expected<TokenId, std::string>(parsing::Token)> internToken) {
    auto code = WireEnum<SyntaxKind>::encode(snapshot.kind);
    auto descriptors = getSyntaxFields(snapshot.kind);
    if (!code || !descriptors || descriptors->size() != snapshot.fields.size())
        return nonstd::make_unexpected("unsupported syntax snapshot"s);
    SyntaxPayload value;
    value.kind = *code;
    value.containsEnum = snapshot.containsEnum;
    if (snapshot.parent) {
        auto parent = internSyntax(*snapshot.parent);
        if (!parent)
            return nonstd::make_unexpected(parent.error());
        if (!parent->value)
            return nonstd::make_unexpected("missing syntax parent ID"s);
        value.parent = *parent;
    }
    for (size_t i = 0; i < snapshot.fields.size(); i++) {
        auto& field = snapshot.fields[i];
        if (field.name != (*descriptors)[i].name)
            return nonstd::make_unexpected("mismatched syntax snapshot field"s);
        value.fields.emplace_back();
        for (auto child : field.children) {
            if (child.isToken()) {
                auto id = internToken(child.token());
                if (!id)
                    return nonstd::make_unexpected(id.error());
                value.fields.back().push_back({RecordDomain::Token, id->value});
            }
            else {
                auto accepts = (*descriptors)[i].acceptsNode;
                if (!child.node() || !accepts || !accepts(child.node()->kind))
                    return nonstd::make_unexpected("invalid syntax snapshot child"s);
                auto id = internSyntax(*child.node());
                if (!id)
                    return nonstd::make_unexpected(id.error());
                value.fields.back().push_back({RecordDomain::Syntax, id->value});
            }
        }
    }
    if (!validateSyntaxFields(value))
        return nonstd::make_unexpected("invalid syntax snapshot references"s);
    return value;
}

nonstd::expected<SyntaxNode*, std::string> restoreSyntaxValue(
    BumpAllocator& alloc, const SyntaxPayload& value,
    function_ref<nonstd::expected<SyntaxNode*, std::string>(SyntaxId)> resolveSyntax,
    function_ref<nonstd::expected<parsing::Token, std::string>(TokenId)> resolveToken) {
    if (!validateSyntaxFields(value))
        return nonstd::make_unexpected("invalid syntax record fields"s);
    auto kind = *WireEnum<SyntaxKind>::decode(value.kind);
    auto descriptors = *getSyntaxFields(kind);
    std::vector<std::vector<TokenOrSyntax>> fields;
    fields.reserve(value.fields.size());
    for (size_t i = 0; i < value.fields.size(); i++) {
        fields.emplace_back();
        fields.back().reserve(value.fields[i].size());
        for (auto element : value.fields[i]) {
            if (element.domain == RecordDomain::Token) {
                auto token = resolveToken(TokenId{element.id});
                if (!token)
                    return nonstd::make_unexpected(token.error());
                fields.back().emplace_back(*token);
            }
            else {
                auto node = resolveSyntax(SyntaxId{element.id});
                if (!node)
                    return nonstd::make_unexpected(node.error());
                if (!*node || !descriptors[i].acceptsNode((*node)->kind))
                    return nonstd::make_unexpected("wrong syntax child type"s);
                fields.back().emplace_back(*node);
            }
        }
    }
    return restoreSyntax(alloc, kind, value.containsEnum, fields);
}
} // namespace slang::serialization::detail
