// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ExpressionGraph.h"

#include "BinaryExpressionCodec.h"
#include "ConcatenationRecords.h"
#include "ConditionalExpressionRecords.h"
#include "ConversionExpressionRecords.h"
#include "InvalidExpressionCodec.h"
#include "LiteralRecords.h"
#include "MemberAccessExpressionCodec.h"
#include "PatternRecords.h"
#include "SelectExpressionRecords.h"
#include "TaggedUnionExpressionCodec.h"
#include "UnaryExpressionCodec.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {

nonstd::expected<std::vector<size_t>, std::string> orderExpressionRecords(
    const RecordTableView& view, std::span<const BuiltinReference> builtins,
    const SyntaxGraphLimits& limits) {
    struct Node {
        size_t recordIndex;
        size_t firstChild;
        size_t childCount;
        size_t remainingChildren = 0;
        size_t firstParent = SIZE_MAX;
        uint64_t depth = 1;
    };
    struct ParentEdge {
        size_t parent;
        size_t next;
    };
    std::vector<Node> nodes;
    struct Child {
        Reference reference;
        bool pattern;
    };
    std::vector<Child> children;
    flat_hash_map<uint64_t, size_t> indices;
    uint64_t remainingEdges = limits.maxEdges;
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        auto& record = view.getRecords()[i];
        auto kind = RecordKind(record.kind);
        if (!isExpressionRecordKind(kind) && !isPatternRecordKind(kind))
            continue;
        if (nodes.size() >= limits.maxObjects || view.getPayload(i).size() > limits.maxBytes)
            return nonstd::make_unexpected("expression graph object or byte limit exceeded"s);
        auto firstChild = children.size();
        auto addChild = [&](const Reference& child, bool pattern = false) {
            if (child.tag == ReferenceTag::Null)
                return true;
            if (!remainingEdges)
                return false;
            remainingEdges--;
            children.push_back({child, pattern});
            return true;
        };
        if (auto patternKind = getPatternKind(kind)) {
            auto payload = decodePatternPayload(view.getPayload(i), *patternKind, builtins,
                                                limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->expression) || !addChild(payload->child, true))
                return nonstd::make_unexpected("pattern child edge limit exceeded"s);
            for (auto& field : payload->fields)
                if (!addChild(field.pattern, true))
                    return nonstd::make_unexpected("pattern child edge limit exceeded"s);
        }
        else if (kind == RecordKind::ConditionalExpression) {
            auto payload = decodeConditionalExpressionPayload(view.getPayload(i), builtins,
                                                              limits.maxEdges, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->left) || !addChild(payload->right))
                return nonstd::make_unexpected("conditional child edge limit exceeded"s);
            for (auto& condition : payload->conditions)
                if (!addChild(condition.expression) || !addChild(condition.pattern, true))
                    return nonstd::make_unexpected("conditional predicate edge limit exceeded"s);
        }
        else if (kind == RecordKind::TaggedUnionExpression) {
            auto payload = decodeTaggedUnionExpressionPayload(view.getPayload(i), builtins,
                                                              limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->value))
                return nonstd::make_unexpected("tagged union child edge limit exceeded"s);
        }
        else if (kind == RecordKind::MemberAccessExpression) {
            auto payload = decodeMemberAccessExpressionPayload(view.getPayload(i), builtins,
                                                               limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->value))
                return nonstd::make_unexpected("member access child edge limit exceeded"s);
        }
        else if (kind == RecordKind::InvalidExpression) {
            auto payload = decodeInvalidExpressionPayload(view.getPayload(i), builtins,
                                                          limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->child))
                return nonstd::make_unexpected("expression graph child edge limit exceeded"s);
        }
        else if (kind == RecordKind::ConcatenationExpression ||
                 kind == RecordKind::ReplicationExpression) {
            auto expressionKind = kind == RecordKind::ConcatenationExpression
                                      ? ast::ExpressionKind::Concatenation
                                      : ast::ExpressionKind::Replication;
            auto payload = decodeConcatenationPayload(view.getPayload(i), expressionKind, builtins,
                                                      limits.maxEdges, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->count))
                return nonstd::make_unexpected("replication count edge limit exceeded"s);
            for (auto operand : payload->operands)
                if (!addChild(operand))
                    return nonstd::make_unexpected("concatenation operand edge limit exceeded"s);
        }
        else if (kind == RecordKind::ElementSelectExpression ||
                 kind == RecordKind::RangeSelectExpression) {
            auto expressionKind = kind == RecordKind::ElementSelectExpression
                                      ? ast::ExpressionKind::ElementSelect
                                      : ast::ExpressionKind::RangeSelect;
            auto payload = decodeSelectExpressionPayload(view.getPayload(i), expressionKind,
                                                         builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->value) || !addChild(payload->left) || !addChild(payload->right))
                return nonstd::make_unexpected("select child edge limit exceeded"s);
        }
        else if (kind == RecordKind::BinaryExpression) {
            auto payload = decodeBinaryExpressionPayload(view.getPayload(i), builtins,
                                                         limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->left) || !addChild(payload->right))
                return nonstd::make_unexpected("expression graph child edge limit exceeded"s);
        }
        else if (kind == RecordKind::UnaryExpression) {
            auto payload = decodeUnaryExpressionPayload(view.getPayload(i), builtins,
                                                        limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->operand))
                return nonstd::make_unexpected("expression graph child edge limit exceeded"s);
        }
        else if (kind == RecordKind::ConversionExpression) {
            auto payload = decodeConversionExpressionPayload(view.getPayload(i), builtins,
                                                             limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (!addChild(payload->operand))
                return nonstd::make_unexpected("expression graph child edge limit exceeded"s);
        }
        else if (kind != RecordKind::NamedValue && kind != RecordKind::DataTypeExpression &&
                 kind != RecordKind::TypeReferenceExpression && !getLiteralExpressionKind(kind)) {
            return nonstd::make_unexpected("unsupported expression graph kind"s);
        }
        indices.emplace(record.id, nodes.size());
        nodes.push_back({i, firstChild, children.size() - firstChild});
    }
    std::vector<size_t> ready;
    std::vector<ParentEdge> parents;
    for (size_t i = 0; i < nodes.size(); i++) {
        auto& node = nodes[i];
        for (auto edge : std::span(children).subspan(node.firstChild, node.childCount)) {
            auto ref = edge.reference;
            if (ref.tag != ReferenceTag::Local)
                continue;
            auto child = indices.find(ref.value);
            if (child == indices.end())
                return nonstd::make_unexpected("expression child targets a missing expression"s);
            auto childKind = RecordKind(view.getRecords()[nodes[child->second].recordIndex].kind);
            if (isPatternRecordKind(childKind) != edge.pattern)
                return nonstd::make_unexpected("semantic operand targets wrong object category"s);
            parents.push_back({i, nodes[child->second].firstParent});
            nodes[child->second].firstParent = parents.size() - 1;
            node.remainingChildren++;
        }
        if (!node.remainingChildren)
            ready.push_back(i);
    }
    std::vector<size_t> result;
    result.reserve(nodes.size());
    for (size_t cursor = 0; cursor < ready.size(); cursor++) {
        auto& node = nodes[ready[cursor]];
        if (node.depth > limits.maxDepth)
            return nonstd::make_unexpected("expression child depth limit exceeded"s);
        result.push_back(node.recordIndex);
        for (auto edge = node.firstParent; edge != SIZE_MAX; edge = parents[edge].next) {
            if (node.depth >= limits.maxDepth)
                return nonstd::make_unexpected("expression child depth limit exceeded"s);
            auto& parent = nodes[parents[edge].parent];
            parent.depth = std::max(parent.depth, node.depth + 1);
            if (!--parent.remainingChildren)
                ready.push_back(parents[edge].parent);
        }
    }
    if (result.size() != nodes.size())
        return nonstd::make_unexpected("cyclic expression child graph"s);
    return result;
}

} // namespace slang::serialization::detail
