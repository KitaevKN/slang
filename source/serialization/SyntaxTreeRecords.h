// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "TokenRecords.h"
#include "SlcuRecordKind.h"

namespace slang::serialization::detail {

struct SyntaxTreePayload {
    SyntaxId root;
    LibraryId library;
    bool isLibraryUnit = false;
    bool operator==(const SyntaxTreePayload&) const = default;
};

// A borrowed body in the appropriate metadata section, owned by a local tree.
struct TreeStateView {
    ObjectId owner;
    std::span<const byte> body;
};

SLANG_EXPORT bool validateSyntaxTreePayload(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeSyntaxTreePayload(
    const SyntaxTreePayload& value);
SLANG_EXPORT nonstd::expected<SyntaxTreePayload, std::string> decodeSyntaxTreePayload(
    std::span<const byte> bytes);

SLANG_EXPORT bool validateTreeParserState(std::span<const byte> bytes);
SLANG_EXPORT bool validateTreePreprocessorState(std::span<const byte> bytes);
SLANG_EXPORT bool validateTreeOptionsState(std::span<const byte> bytes);
SLANG_EXPORT bool validateTreeDiagnosticState(std::span<const byte> bytes);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeTreeState(
    RecordKind kind, ObjectId owner, std::span<const byte> body);
SLANG_EXPORT nonstd::expected<TreeStateView, std::string> decodeTreeState(
    RecordKind kind, std::span<const byte> bytes, uint64_t maxBytes = uint64_t(1) << 30);

struct SyntaxTreeRecordGroup {
    ObjectId id;
    SyntaxTreePayload value;
    size_t parser = SIZE_MAX;
    size_t preprocessor = SIZE_MAX;
    size_t options = SIZE_MAX;
    size_t diagnostics = SIZE_MAX;
};

// Requires exactly one of each state record for every tree object. Returned
// indices address the supplied record view; bodies are decoded with shared graph
// resolvers later. This does not validate all metadata edges or RegisteredUnit.
SLANG_EXPORT nonstd::expected<std::vector<SyntaxTreeRecordGroup>, std::string> indexSyntaxTrees(
    const RecordTableView& view, uint64_t maxTrees = 1'000'000);

} // namespace slang::serialization::detail
