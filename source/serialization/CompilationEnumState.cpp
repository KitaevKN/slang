// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationEnumState.h"

#include "CompilationRegistrationSnapshot.h"
#include "EnumSnapshot.h"
#include "RecordIO.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, CompilationEnumPayload* output, uint64_t limit) {
    BinaryReader reader(bytes);
    uint64_t count, previous = 0;
    if (!readCount(reader, count, 8, limit))
        return false;
    for (uint64_t i = 0; i < count; i++) {
        ObjectId id;
        if (!readId(reader, id) || id.value <= previous)
            return false;
        previous = id.value;
        if (output)
            output->declarations.push_back(id);
    }
    return !reader.remaining();
}
} // namespace

bool validateCompilationEnumPayload(std::span<const byte> bytes) {
    return readPayload(bytes, nullptr, UINT64_MAX);
}

nonstd::expected<std::vector<byte>, std::string> encodeCompilationEnums(
    const CompilationEnumPayload& value) {
    std::vector<byte> bytes;
    appendInteger(bytes, value.declarations.size(), 8);
    uint64_t previous = 0;
    for (auto id : value.declarations) {
        if (!id.value || id.value <= previous)
            return nonstd::make_unexpected("enum registry identities must be sorted and unique"s);
        previous = id.value;
        writeId(bytes, id);
    }
    return bytes;
}

nonstd::expected<CompilationEnumPayload, std::string> decodeCompilationEnums(
    std::span<const byte> bytes, uint64_t maxEntries) {
    CompilationEnumPayload result;
    if (!readPayload(bytes, &result, maxEntries))
        return nonstd::make_unexpected("invalid enum registry framing, order or limit"s);
    return result;
}

nonstd::expected<CompilationEnumSnapshot, std::string> CompilationRegistrationSnapshotAccess::
    captureEnums(const ast::Compilation& compilation, uint64_t maxEntries, uint64_t maxEdges,
                 uint64_t maxDepth) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    if (compilation.finalized || compilation.finalizing ||
        compilation.enumDeclarations.size() > maxEntries)
        return fail("invalid enum registry capture checkpoint or limit");
    // Parser metadata already records lexical enum order, including nodes with
    // missing / identical source locations. Reading it does not revisit syntax.
    flat_hash_map<const syntax::EnumTypeSyntax*, std::pair<uint64_t, uint64_t>> syntaxOrder;
    for (size_t i = 0; i < compilation.syntaxTrees.size(); i++) {
        auto& types = compilation.syntaxTrees[i]->getMetadata().enumTypes;
        if (types.size() > maxEdges)
            return fail("enum metadata edge limit exceeded");
        maxEdges -= types.size();
        for (size_t j = 0; j < types.size(); j++)
            syntaxOrder.emplace(types[j], std::pair{i + 1, j + 1});
    }
    using ScopeStep = std::tuple<uint32_t, uint32_t, std::string_view>;
    struct Entry {
        const ast::EnumDeclaration* declaration;
        std::tuple<uint64_t, uint64_t, uint32_t, uint64_t> syntaxKey;
        std::vector<ScopeStep> scopePath;
    };
    std::vector<Entry> entries;
    for (auto& [key, declaration] : compilation.enumDeclarations) {
        if (!declaration || std::get<0>(key) != &declaration->syntax ||
            std::get<1>(key) != &declaration->scope || declaration->values.size() > maxEdges)
            return fail("invalid native enum registry key or edge limit");
        maxEdges -= declaration->values.size();
        auto saved = EnumDeclarationSnapshotAccess::capture(compilation, *declaration);
        if (!saved)
            return nonstd::make_unexpected(saved.error());
        auto loc = declaration->syntax.getFirstToken().location();
        auto order = syntaxOrder.find(&declaration->syntax);
        std::pair<uint64_t, uint64_t> ordinal = order == syntaxOrder.end()
                                                    ? std::pair<uint64_t, uint64_t>{0, 0}
                                                    : order->second;
        Entry entry{declaration,
                    {ordinal.first, ordinal.second, loc.buffer().getId(), loc.offset()},
                    {}};
        flat_hash_set<const ast::Scope*> visited;
        for (auto scope = &declaration->scope; scope; scope = scope->asSymbol().getParentScope()) {
            if (!maxEdges || entry.scopePath.size() >= maxDepth || !visited.emplace(scope).second ||
                &scope->getCompilation() != &compilation)
                return fail("invalid enum scope ancestry or limit");
            maxEdges--;
            auto& symbol = scope->asSymbol();
            entry.scopePath.emplace_back(uint32_t(symbol.kind), uint32_t(symbol.getIndex()),
                                         symbol.name);
        }
        std::ranges::reverse(entry.scopePath);
        entries.push_back(std::move(entry));
    }
    std::ranges::sort(entries, [](const auto& a, const auto& b) {
        return std::tie(a.syntaxKey, a.scopePath) < std::tie(b.syntaxKey, b.scopePath);
    });
    CompilationEnumSnapshot result;
    for (size_t i = 0; i < entries.size(); i++) {
        if (i && entries[i].syntaxKey == entries[i - 1].syntaxKey &&
            entries[i].scopePath == entries[i - 1].scopePath)
            return fail("enum registry has indistinguishable discovery roots");
        result.declarations.push_back(entries[i].declaration);
    }
    return result;
}

nonstd::expected<void, std::string> CompilationRegistrationSnapshotAccess::restoreEnums(
    ast::Compilation& compilation, const CompilationEnumSnapshot& snapshot) {
    if (compilation.isFrozen() || compilation.finalized || compilation.finalizing ||
        !compilation.enumDeclarations.empty())
        return nonstd::make_unexpected("enum registry requires an empty mutable destination"s);
    decltype(compilation.enumDeclarations) pending;
    for (auto declaration : snapshot.declarations) {
        if (!declaration)
            return nonstd::make_unexpected("null restored enum declaration"s);
        auto saved = EnumDeclarationSnapshotAccess::capture(compilation, *declaration);
        if (!saved)
            return nonstd::make_unexpected(saved.error());
        if (!pending.emplace(std::tuple{&declaration->syntax, &declaration->scope}, declaration)
                 .second)
            return nonstd::make_unexpected("duplicate restored enum registry key"s);
    }
    compilation.enumDeclarations = std::move(pending);
    return {};
}

} // namespace slang::serialization::detail
