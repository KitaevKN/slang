// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT

#include "SourceGraph.h"

#include <array>

namespace slang::serialization::detail {

nonstd::expected<SourceReference, std::string> CapturedSourceGraph::getLocation(
    SourceLocation location) const {
    if (location == SourceLocation::NoLocation)
        return SourceReference{UINT64_MAX, 0};
    if (!location.valid()) {
        if (location.offset())
            return nonstd::make_unexpected(std::string("invalid absent source location"));
        return SourceReference{};
    }
    auto it = sourceIds.find(location.buffer());
    if (it == sourceIds.end() || !it->second)
        return nonstd::make_unexpected(std::string("location is outside the source closure"));
    return SourceReference{it->second, location.offset()};
}

nonstd::expected<SourceLocation, std::string> RestoredSourceGraph::getLocation(
    SourceReference location) const {
    if (location.source == UINT64_MAX && !location.offset)
        return SourceLocation::NoLocation;
    if (!location.source && !location.offset)
        return SourceLocation{};
    if (!location.source || location.source >= buffers.size() ||
        location.source >= maxOffsets.size() ||
        location.offset > maxOffsets[size_t(location.source)]) {
        return nonstd::make_unexpected(std::string("invalid remapped source location"));
    }
    return SourceLocation(buffers[size_t(location.source)], location.offset);
}

nonstd::expected<CapturedSourceGraph, std::string> captureSourceGraph(
    const SourceManager& manager, std::span<const BufferID> roots,
    const SourceGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (roots.size() > limits.maxSources)
        return fail("source root limit exceeded");

    struct Frame {
        BufferID id;
        std::variant<FileSnapshot, ExpansionSnapshot> snapshot;
        std::array<SourceLocation, 3> references{};
        const SourceLibrary* library = nullptr;
        size_t next = 0;
    };
    CapturedSourceGraph result;
    std::vector<Frame> stack;
    flat_hash_map<const SourceLibrary*, uint64_t> libraries;
    auto push = [&](BufferID id) -> std::string {
        if (result.sourceIds.size() >= limits.maxSources || stack.size() >= limits.maxDepth)
            return "source graph limit exceeded";
        Frame frame;
        frame.id = id;
        if (auto file = SourceSnapshotAccess::captureFile(manager, id)) {
            frame.snapshot = std::move(*file);
            frame.references[0] = manager.getIncludedFrom(id);
            frame.library = manager.getLibraryFor(id);
        }
        else if (auto expansion = SourceSnapshotAccess::captureExpansion(manager, id)) {
            frame.references = {expansion->originalLoc, expansion->expansionRange.start(),
                                expansion->expansionRange.end()};
            frame.snapshot = std::move(*expansion);
        }
        else {
            return "invalid source root or dependency";
        }
        result.sourceIds.emplace(id, 0);
        stack.push_back(std::move(frame));
        return {};
    };

    for (auto root : roots) {
        if (!result.sourceIds.contains(root)) {
            if (auto error = push(root); !error.empty())
                return fail(std::move(error));
        }
        while (!stack.empty()) {
            auto& frame = stack.back();
            if (frame.next != frame.references.size()) {
                auto location = frame.references[frame.next++];
                if (!location.valid()) {
                    if (location.offset())
                        return fail("invalid absent source location");
                    continue;
                }
                auto it = result.sourceIds.find(location.buffer());
                if (it != result.sourceIds.end()) {
                    if (!it->second)
                        return fail("cyclic source provenance");
                }
                else if (auto error = push(location.buffer()); !error.empty()) {
                    return fail(std::move(error));
                }
                continue;
            }
            std::array<SourceReference, 3> references;
            for (size_t i = 0; i < references.size(); i++) {
                auto reference = result.getLocation(frame.references[i]);
                if (!reference)
                    return fail(reference.error());
                references[i] = *reference;
            }
            if (auto file = std::get_if<FileSnapshot>(&frame.snapshot)) {
                uint64_t libraryId = 0;
                if (frame.library) {
                    auto [it, inserted] = libraries.emplace(frame.library, libraries.size() + 1);
                    if (inserted)
                        result.graph.libraries.push_back(*frame.library);
                    libraryId = it->second;
                }
                result.graph.sources.emplace_back(
                    FileSourceRecord{std::move(*file), references[0], libraryId});
            }
            else {
                auto& expansion = std::get<ExpansionSnapshot>(frame.snapshot);
                result.graph.sources.emplace_back(
                    MacroSourceRecord{references[0], references[1], references[2],
                                      std::move(expansion.macroName), expansion.isMacroArg});
            }
            result.sourceIds.at(frame.id) = result.graph.sources.size();
            stack.pop_back();
        }
        result.graph.roots.push_back(result.sourceIds.at(root));
    }
    auto valid = validateSourceGraph(result.graph, limits);
    if (!valid)
        return fail(valid.error());
    return result;
}

nonstd::expected<void, std::string> validateSourceGraph(const SourceGraph& graph,
                                                        const SourceGraphLimits& limits,
                                                        std::vector<uint64_t>* locationLimits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (graph.sources.size() > limits.maxSources || graph.libraries.size() > limits.maxSources ||
        graph.roots.size() > limits.maxSources)
        return fail("source graph count limit exceeded");

    size_t remaining = limits.maxBytes;
    auto consume = [&](size_t size) {
        if (size > remaining)
            return false;
        remaining -= size;
        return true;
    };
    auto path = [&](const std::filesystem::path& value) {
        return value.native().size() <= remaining / sizeof(std::filesystem::path::value_type) &&
               consume(value.native().size() * sizeof(std::filesystem::path::value_type));
    };
    std::set<std::string_view> names;
    for (auto& library : graph.libraries) {
        if (!consume(sizeof(SourceLibrary)) || !consume(library.name.size()))
            return fail("source graph byte limit exceeded");
        if (!names.insert(library.name).second)
            return fail("duplicate source library name");
        for (auto& dir : library.includeDirs) {
            if (!consume(sizeof(std::filesystem::path)) || !path(dir))
                return fail("source graph byte limit exceeded");
        }
    }
    for (auto root : graph.roots) {
        if (!root || root > graph.sources.size())
            return fail("invalid source root");
        if (!consume(sizeof(uint64_t)))
            return fail("source graph byte limit exceeded");
    }

    // This pass checks references before allocating runtime buffers. Keeping IDs
    // topological bounds traversal cost and makes cycles impossible, without DFS.
    std::vector<size_t> depths;
    std::vector<uint64_t> spellingOffsets;
    if (graph.sources.size() > remaining / (sizeof(size_t) + sizeof(uint64_t)))
        return fail("source graph byte limit exceeded");
    consume(graph.sources.size() * (sizeof(size_t) + sizeof(uint64_t)));
    depths.reserve(graph.sources.size());
    spellingOffsets.reserve(graph.sources.size());
    const uint64_t maxOffset = SourceLocation::NoLocation.offset();
    for (size_t i = 0; i < graph.sources.size(); i++) {
        size_t depth = 1;
        auto reference = [&](SourceReference location, bool nullable) {
            if (!location.source)
                return nullable && !location.offset;
            if (location.source > i || location.offset > maxOffset)
                return false;
            size_t index = size_t(location.source - 1);
            depth = std::max(depth, depths[index] + 1);
            if (auto file = std::get_if<FileSourceRecord>(&graph.sources[index])) {
                size_t length = file->snapshot.originalBytes.size();
                return file->snapshot.appendSentinel ? location.offset <= length
                                                     : location.offset < length;
            }
            return location.offset <= maxOffset - spellingOffsets[index];
        };
        uint64_t spellingOffset = 0;
        if (auto file = std::get_if<FileSourceRecord>(&graph.sources[i])) {
            if (!reference(file->includedFrom, true) || file->library > graph.libraries.size())
                return fail("invalid file source reference");
            auto& snapshot = file->snapshot;
            if (!consume(sizeof(FileSourceRecord)) || !consume(snapshot.originalBytes.size()) ||
                !consume(snapshot.name.size()) || !path(snapshot.fullPath) ||
                !path(snapshot.directory))
                return fail("source graph byte limit exceeded");
            for (auto& directive : snapshot.lineDirectives) {
                if (!consume(sizeof(FileSnapshot::LineDirective)) ||
                    !consume(directive.name.size()) || !consume(directive.writtenName.size()))
                    return fail("source graph byte limit exceeded");
            }
            for (auto& directive : snapshot.diagnosticDirectives) {
                if (!consume(sizeof(FileSnapshot::DiagnosticDirective)) ||
                    !consume(directive.name.size()))
                    return fail("source graph byte limit exceeded");
            }
        }
        else {
            auto& macro = std::get<MacroSourceRecord>(graph.sources[i]);
            if (!reference(macro.original, false) || !reference(macro.expansionStart, false) ||
                !reference(macro.expansionEnd, false))
                return fail("invalid macro source reference");
            if (macro.expansionStart.source == macro.expansionEnd.source &&
                macro.expansionStart.offset > macro.expansionEnd.offset)
                return fail("reversed macro expansion range");
            spellingOffset = spellingOffsets[size_t(macro.original.source - 1)] +
                             macro.original.offset;
            if (!consume(sizeof(MacroSourceRecord)) || !consume(macro.name.size()))
                return fail("source graph byte limit exceeded");
        }
        if (depth > limits.maxDepth)
            return fail("source graph depth limit exceeded");
        depths.push_back(depth);
        spellingOffsets.push_back(spellingOffset);
    }
    if (locationLimits) {
        std::vector<uint64_t> offsets;
        offsets.reserve(graph.sources.size() + 1);
        offsets.push_back(0);
        for (size_t i = 0; i < graph.sources.size(); i++) {
            if (auto file = std::get_if<FileSourceRecord>(&graph.sources[i])) {
                auto size = file->snapshot.originalBytes.size();
                if (size > maxOffset || (!file->snapshot.appendSentinel && !size))
                    return fail("invalid source storage length");
                offsets.push_back(file->snapshot.appendSentinel ? size : size - 1);
            }
            else {
                offsets.push_back(maxOffset - spellingOffsets[i]);
            }
        }
        *locationLimits = std::move(offsets);
    }
    return {};
}

nonstd::expected<RestoredSourceGraph, std::string> restoreSourceGraph(
    SourceManager& manager, const SourceGraph& graph,
    std::span<const SourceLibrary* const> libraries, const SourceGraphLimits& limits) {
    return SourceSnapshotAccess::restoreGraph(manager, graph, libraries, limits);
}

} // namespace slang::serialization::detail
