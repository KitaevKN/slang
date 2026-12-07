// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT

#include "SourceSnapshot.h"

#include "SourceGraph.h"

#include "slang/diagnostics/Diagnostics.h"

namespace slang::serialization::detail {

bool SourceSnapshotAccess::isValidLocation(const SourceManager& manager, SourceLocation location) {
    auto id = location.buffer().getId();
    if (!id || id >= manager.bufferEntries.size())
        return false;
    if (auto info = std::get_if<SourceManager::FileInfo>(&manager.bufferEntries[id]))
        return info->data && location.offset() < info->data->mem.size();
    return true;
}

std::optional<ExpansionSnapshot> SourceSnapshotAccess::captureExpansion(
    const SourceManager& manager, BufferID buffer) {
    std::shared_lock lock(manager.mutex);
    if (!buffer || buffer.getId() >= manager.bufferEntries.size())
        return {};
    auto info = std::get_if<SourceManager::ExpansionInfo>(&manager.bufferEntries[buffer.getId()]);
    if (!info)
        return {};
    return ExpansionSnapshot{info->originalLoc, info->expansionRange, info->isMacroArg,
                             std::string(info->macroName)};
}

nonstd::expected<SourceLocation, std::string> SourceSnapshotAccess::restoreExpansion(
    SourceManager& manager, const ExpansionSnapshot& snapshot) {
    std::unique_lock lock(manager.mutex);
    if (manager.bufferEntries.size() >= SourceLocation::NoLocation.buffer().getId())
        return nonstd::make_unexpected(std::string("source buffer limit exceeded"));
    if (!isValidLocation(manager, snapshot.originalLoc) ||
        !isValidLocation(manager, snapshot.expansionRange.start()) ||
        !isValidLocation(manager, snapshot.expansionRange.end())) {
        return nonstd::make_unexpected(std::string("invalid macro expansion location"));
    }
    auto start = snapshot.expansionRange.start();
    auto end = snapshot.expansionRange.end();
    if (start.buffer() == end.buffer() && start.offset() > end.offset())
        return nonstd::make_unexpected(std::string("reversed macro expansion range"));
    return restoreExpansionImpl(manager, snapshot);
}

SourceLocation SourceSnapshotAccess::restoreExpansionImpl(SourceManager& manager,
                                                          const ExpansionSnapshot& snapshot) {
    // All targets already exist, so a restored entry cannot introduce a cycle.
    auto& name = *manager.importedNames.insert(snapshot.macroName).first;
    SourceManager::ExpansionInfo info(snapshot.originalLoc, snapshot.expansionRange,
                                      snapshot.isMacroArg);
    info.macroName = name;
    SourceLocation result(BufferID(uint32_t(manager.bufferEntries.size()), name), 0);
    manager.bufferEntries.push_back(std::move(info));
    return result;
}

std::optional<FileSnapshot> SourceSnapshotAccess::captureFile(const SourceManager& manager,
                                                              BufferID buffer) {
    std::shared_lock lock(manager.mutex);
    if (!buffer || buffer.getId() >= manager.bufferEntries.size())
        return {};
    auto info = std::get_if<SourceManager::FileInfo>(&manager.bufferEntries[buffer.getId()]);
    if (!info || !info->data)
        return {};

    const auto& file = *info->data;
    FileSnapshot result;
    result.name = file.name;
    result.fullPath = file.fullPath;
    result.directory = *file.directory;
    result.originalBytes.assign(file.mem.data(), file.originalLength);
    result.appendSentinel = file.mem.size() != file.originalLength;
    result.sortKey = info->sortKey;
    result.kind = info->bufferKind;
    for (auto& directive : info->lineDirectives) {
        result.lineDirectives.push_back({directive.fileName->name, directive.fileName->writtenName,
                                         directive.lineInFile, directive.lineOfDirective,
                                         directive.level});
    }
    if (auto it = manager.diagDirectives.find(buffer); it != manager.diagDirectives.end()) {
        for (auto& directive : it->second) {
            result.diagnosticDirectives.push_back({std::string(directive.name), directive.offset,
                                                   directive.severity, directive.kind});
        }
    }
    return result;
}

nonstd::expected<SourceSnapshotAccess::PreparedFile, std::string> SourceSnapshotAccess::prepareFile(
    const FileSnapshot& snapshot) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (SourceLocation({}, snapshot.originalBytes.size()).offset() != snapshot.originalBytes.size())
        return fail("source snapshot exceeds location offset limit");
    if (!snapshot.appendSentinel &&
        (snapshot.originalBytes.empty() || snapshot.originalBytes.back() != '\0')) {
        return fail("source snapshot has no runtime sentinel");
    }
    switch (snapshot.kind) {
        case SourceManager::BufferKind::DesignFile:
        case SourceManager::BufferKind::LibraryFile:
        case SourceManager::BufferKind::LibraryMap:
        case SourceManager::BufferKind::IncludeFile:
            break;
        default:
            return fail("invalid file buffer kind");
    }

    PreparedFile prepared;
    auto& bytes = prepared.bytes;
    bytes.insert(bytes.end(), snapshot.originalBytes.begin(), snapshot.originalBytes.end());
    if (snapshot.appendSentinel)
        bytes.push_back('\0');

    auto& lineOffsets = prepared.lineOffsets;
    if (!snapshot.lineDirectives.empty())
        SourceManager::computeLineOffsets(bytes, lineOffsets);
    size_t previousLine = 0;
    for (auto& directive : snapshot.lineDirectives) {
        if (!directive.lineInFile || directive.lineInFile > lineOffsets.size() ||
            directive.lineInFile < previousLine || directive.level > 2) {
            return fail("invalid source line directive");
        }
        previousLine = directive.lineInFile;
    }
    for (auto& directive : snapshot.diagnosticDirectives) {
        if (directive.offset >= bytes.size() ||
            directive.kind > SourceManager::DiagnosticDirectiveInfo::WaiverEnd) {
            return fail("invalid source diagnostic directive");
        }
        switch (directive.severity) {
            case DiagnosticSeverity::Ignored:
            case DiagnosticSeverity::Note:
            case DiagnosticSeverity::Warning:
            case DiagnosticSeverity::Error:
            case DiagnosticSeverity::Fatal:
                break;
            default:
                return fail("invalid source diagnostic severity");
        }
    }

    return prepared;
}

nonstd::expected<void, std::string> SourceSnapshotAccess::validateFileSnapshot(
    const FileSnapshot& snapshot) {
    auto prepared = prepareFile(snapshot);
    if (!prepared)
        return nonstd::make_unexpected(prepared.error());
    return {};
}

nonstd::expected<SourceBuffer, std::string> SourceSnapshotAccess::restoreFile(
    SourceManager& manager, const FileSnapshot& snapshot, SourceLocation includedFrom,
    const SourceLibrary* library) {
    auto prepared = prepareFile(snapshot);
    if (!prepared)
        return nonstd::make_unexpected(prepared.error());
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    std::unique_lock lock(manager.mutex);
    // The highest representable buffer ID is reserved for NoLocation.
    if (manager.bufferEntries.size() >= SourceLocation::NoLocation.buffer().getId())
        return fail("source buffer limit exceeded");
    if (!includedFrom.valid() && includedFrom.offset())
        return fail("invalid include location");
    if (includedFrom.valid() && !isValidLocation(manager, includedFrom))
        return fail("invalid include location");

    return restoreFileImpl(manager, snapshot, std::move(*prepared), includedFrom, library);
}

SourceBuffer SourceSnapshotAccess::restoreFileImpl(SourceManager& manager,
                                                   const FileSnapshot& snapshot,
                                                   PreparedFile&& prepared,
                                                   SourceLocation includedFrom,
                                                   const SourceLibrary* library) {
    auto directory = &*manager.directories.insert(snapshot.directory).first;
    auto file = std::make_unique<SourceManager::FileData>(directory, snapshot.name,
                                                          std::move(prepared.bytes),
                                                          snapshot.fullPath,
                                                          snapshot.originalBytes.size());
    file->lineOffsets = std::move(prepared.lineOffsets);
    SourceManager::FileInfo info(file.get(), library, includedFrom, snapshot.sortKey);
    info.bufferKind = snapshot.kind;
    for (auto& directive : snapshot.lineDirectives) {
        auto name =
            &*manager.lineDirectiveNames.insert({directive.name, directive.writtenName}).first;
        info.lineDirectives.emplace_back(name, directive.lineInFile, directive.lineOfDirective,
                                         directive.level);
    }
    std::vector<SourceManager::DiagnosticDirectiveInfo> directives;
    for (auto& directive : snapshot.diagnosticDirectives) {
        auto& name = *manager.importedNames.insert(directive.name).first;
        directives.emplace_back(name, directive.offset, directive.severity, directive.kind);
    }

    BufferID id(uint32_t(manager.bufferEntries.size()), file->name);
    SourceBuffer result{std::string_view(file->mem.data(), file->mem.size()), library, id};
    manager.importedFiles.push_back(std::move(file));
    manager.bufferEntries.push_back(std::move(info));
    if (!directives.empty())
        manager.diagDirectives.emplace(id, std::move(directives));
    return result;
}

nonstd::expected<RestoredSourceGraph, std::string> SourceSnapshotAccess::restoreGraph(
    SourceManager& manager, const SourceGraph& graph,
    std::span<const SourceLibrary* const> libraries, const SourceGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    std::vector<uint64_t> locationLimits;
    auto valid = validateSourceGraph(graph, limits, &locationLimits);
    if (!valid)
        return fail(valid.error());
    if (libraries.size() != graph.libraries.size())
        return fail("source library mapping count mismatch");
    for (size_t i = 0; i < libraries.size(); i++) {
        if (!libraries[i] || libraries[i]->name != graph.libraries[i].name)
            return fail("source library mapping identity mismatch");
    }

    std::vector<std::optional<PreparedFile>> prepared(graph.sources.size());
    for (size_t i = 0; i < graph.sources.size(); i++) {
        if (auto file = std::get_if<FileSourceRecord>(&graph.sources[i])) {
            auto value = prepareFile(file->snapshot);
            if (!value)
                return fail(value.error());
            prepared[i] = std::move(*value);
        }
    }
    RestoredSourceGraph result;
    result.buffers.reserve(graph.sources.size() + 1);
    result.maxOffsets = std::move(locationLimits);
    result.roots.reserve(graph.roots.size());
    result.buffers.emplace_back();

    std::unique_lock lock(manager.mutex);
    size_t maxId = SourceLocation::NoLocation.buffer().getId();
    if (manager.bufferEntries.size() > maxId ||
        graph.sources.size() > maxId - manager.bufferEntries.size())
        return fail("source buffer limit exceeded");
    manager.bufferEntries.reserve(manager.bufferEntries.size() + graph.sources.size());
    auto location = [&](SourceReference reference) {
        return SourceLocation(result.buffers[size_t(reference.source)], reference.offset);
    };

    for (size_t i = 0; i < graph.sources.size(); i++) {
        if (auto file = std::get_if<FileSourceRecord>(&graph.sources[i])) {
            auto library = file->library ? libraries[size_t(file->library - 1)] : nullptr;
            auto buffer = restoreFileImpl(manager, file->snapshot, std::move(*prepared[i]),
                                          location(file->includedFrom), library);
            result.buffers.push_back(buffer.id);
        }
        else {
            auto& macro = std::get<MacroSourceRecord>(graph.sources[i]);
            ExpansionSnapshot snapshot{location(macro.original),
                                       {location(macro.expansionStart),
                                        location(macro.expansionEnd)},
                                       macro.isArgument,
                                       macro.name};
            result.buffers.push_back(restoreExpansionImpl(manager, snapshot).buffer());
        }
    }
    for (auto root : graph.roots)
        result.roots.push_back(result.buffers[size_t(root)]);
    return result;
}

} // namespace slang::serialization::detail
