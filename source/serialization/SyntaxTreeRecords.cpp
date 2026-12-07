// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxTreeRecords.h"

#include "DiagnosticRecords.h"
#include "MetadataRecords.h"
#include "RecordIO.h"
#include "SyntaxOptionsRecords.h"

#include "slang/util/FlatMap.h"

namespace slang::serialization::detail {
namespace {
bool readTree(std::span<const byte> bytes, SyntaxTreePayload& value) {
    BinaryReader reader(bytes);
    return readId(reader, value.root) && readId(reader, value.library, true) &&
           readBool(reader, value.isLibraryUnit) && reader.readZeros(7) && !reader.remaining();
}

bool readState(RecordKind kind, std::span<const byte> bytes, TreeStateView& value,
               uint64_t maxBytes) {
    BinaryReader reader(bytes);
    uint64_t size;
    if (!readId(reader, value.owner) || !reader.read(size, 8) || size > maxBytes ||
        !reader.readBytes(size, value.body) || reader.remaining())
        return false;
    switch (kind) {
        case RecordKind::TreeParserState:
            return validateParserMetadataPayload(value.body);
        case RecordKind::TreePreprocessorState:
            return validatePreprocessorMetadataPayload(value.body);
        case RecordKind::TreeOptionsState:
            return validateSyntaxOptionsPayload(value.body);
        case RecordKind::TreeDiagnosticState:
            return validateDiagnosticPayload(value.body);
        default:
            return false;
    }
}
} // namespace

bool validateSyntaxTreePayload(std::span<const byte> bytes) {
    SyntaxTreePayload value;
    return readTree(bytes, value);
}

nonstd::expected<std::vector<byte>, std::string> encodeSyntaxTreePayload(
    const SyntaxTreePayload& value) {
    if (!value.root.value)
        return nonstd::make_unexpected("missing syntax tree root"s);
    std::vector<byte> bytes;
    writeId(bytes, value.root);
    writeId(bytes, value.library);
    appendInteger(bytes, value.isLibraryUnit, 1);
    bytes.insert(bytes.end(), 7, byte{0});
    return bytes;
}

nonstd::expected<SyntaxTreePayload, std::string> decodeSyntaxTreePayload(
    std::span<const byte> bytes) {
    SyntaxTreePayload value;
    if (!readTree(bytes, value))
        return nonstd::make_unexpected("invalid syntax tree object payload"s);
    return value;
}

#define VALIDATE_TREE_STATE(Name, Kind)                               \
    bool Name(std::span<const byte> bytes) {                          \
        TreeStateView value;                                          \
        return readState(RecordKind::Kind, bytes, value, UINT64_MAX); \
    }
VALIDATE_TREE_STATE(validateTreeParserState, TreeParserState)
VALIDATE_TREE_STATE(validateTreePreprocessorState, TreePreprocessorState)
VALIDATE_TREE_STATE(validateTreeOptionsState, TreeOptionsState)
VALIDATE_TREE_STATE(validateTreeDiagnosticState, TreeDiagnosticState)
#undef VALIDATE_TREE_STATE

nonstd::expected<std::vector<byte>, std::string> encodeTreeState(RecordKind kind, ObjectId owner,
                                                                 std::span<const byte> body) {
    std::vector<byte> bytes;
    writeId(bytes, owner);
    appendInteger(bytes, body.size(), 8);
    bytes.insert(bytes.end(), body.begin(), body.end());
    TreeStateView value;
    if (!readState(kind, bytes, value, UINT64_MAX))
        return nonstd::make_unexpected("invalid syntax tree state payload"s);
    return bytes;
}

nonstd::expected<TreeStateView, std::string> decodeTreeState(RecordKind kind,
                                                             std::span<const byte> bytes,
                                                             uint64_t maxBytes) {
    TreeStateView value;
    if (!readState(kind, bytes, value, maxBytes))
        return nonstd::make_unexpected("invalid syntax tree state payload or byte limit"s);
    return value;
}

nonstd::expected<std::vector<SyntaxTreeRecordGroup>, std::string> indexSyntaxTrees(
    const RecordTableView& view, uint64_t maxTrees) {
    std::vector<SyntaxTreeRecordGroup> result;
    flat_hash_map<uint64_t, size_t> trees;
    auto records = view.getRecords();
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].kind != uint32_t(RecordKind::SyntaxTree))
            continue;
        if (result.size() >= maxTrees)
            return nonstd::make_unexpected("syntax tree count limit exceeded"s);
        auto value = decodeSyntaxTreePayload(view.getPayload(i));
        if (!value)
            return nonstd::make_unexpected(value.error());
        auto root = view.find(RecordDomain::Syntax, value->root.value);
        if (!root || records[*root].kind != uint32_t(RecordKind::SyntaxNode))
            return nonstd::make_unexpected("missing syntax tree root object"s);
        if (value->library.value && !view.find(RecordDomain::Library, value->library.value))
            return nonstd::make_unexpected("missing syntax tree library"s);
        trees.emplace(records[i].id, result.size());
        result.push_back({ObjectId{records[i].id}, *value});
    }
    for (size_t i = 0; i < records.size(); i++) {
        auto kind = RecordKind(records[i].kind);
        size_t SyntaxTreeRecordGroup::* field;
        switch (kind) {
            case RecordKind::TreeParserState:
                field = &SyntaxTreeRecordGroup::parser;
                break;
            case RecordKind::TreePreprocessorState:
                field = &SyntaxTreeRecordGroup::preprocessor;
                break;
            case RecordKind::TreeOptionsState:
                field = &SyntaxTreeRecordGroup::options;
                break;
            case RecordKind::TreeDiagnosticState:
                field = &SyntaxTreeRecordGroup::diagnostics;
                break;
            default:
                continue;
        }
        auto state = decodeTreeState(kind, view.getPayload(i), UINT64_MAX);
        if (!state)
            return nonstd::make_unexpected(state.error());
        auto owner = trees.find(state->owner.value);
        if (owner == trees.end())
            return nonstd::make_unexpected("syntax tree state owner is not a local tree"s);
        auto& index = result[owner->second].*field;
        if (index != SIZE_MAX)
            return nonstd::make_unexpected("duplicate syntax tree state"s);
        index = i;
    }
    for (auto& tree : result) {
        if (tree.parser == SIZE_MAX || tree.preprocessor == SIZE_MAX || tree.options == SIZE_MAX ||
            tree.diagnostics == SIZE_MAX)
            return nonstd::make_unexpected("incomplete syntax tree state"s);
    }
    return result;
}

} // namespace slang::serialization::detail
