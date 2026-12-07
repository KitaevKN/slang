// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SourceGraphCodec.h"

#include <map>

#include "slang/diagnostics/Diagnostics.h"
#include "slang/util/String.h"

namespace slang::serialization::detail {
namespace {
std::optional<SourceFileKind> encodeKind(SourceManager::BufferKind kind) {
    switch (kind) {
        case SourceManager::BufferKind::DesignFile:
            return SourceFileKind::Design;
        case SourceManager::BufferKind::LibraryFile:
            return SourceFileKind::Library;
        case SourceManager::BufferKind::LibraryMap:
            return SourceFileKind::LibraryMap;
        case SourceManager::BufferKind::IncludeFile:
            return SourceFileKind::Include;
        default:
            return {};
    }
}
std::optional<SourceDiagnosticSeverity> encodeSeverity(DiagnosticSeverity severity) {
    switch (severity) {
        case DiagnosticSeverity::Ignored:
            return SourceDiagnosticSeverity::Ignored;
        case DiagnosticSeverity::Note:
            return SourceDiagnosticSeverity::Note;
        case DiagnosticSeverity::Warning:
            return SourceDiagnosticSeverity::Warning;
        case DiagnosticSeverity::Error:
            return SourceDiagnosticSeverity::Error;
        case DiagnosticSeverity::Fatal:
            return SourceDiagnosticSeverity::Fatal;
        default:
            return {};
    }
}
std::optional<SourceDiagnosticKind> encodeDirective(
    SourceManager::DiagnosticDirectiveInfo::Kind kind) {
    switch (kind) {
        case SourceManager::DiagnosticDirectiveInfo::Mapping:
            return SourceDiagnosticKind::Mapping;
        case SourceManager::DiagnosticDirectiveInfo::WaiverBegin:
            return SourceDiagnosticKind::WaiverBegin;
        case SourceManager::DiagnosticDirectiveInfo::WaiverEnd:
            return SourceDiagnosticKind::WaiverEnd;
        default:
            return {};
    }
}
} // namespace

nonstd::expected<EncodedSourceGraph, std::string> encodeSourceGraph(
    const SourceGraph& graph, std::span<const SourceReference> extraLocations,
    const SourceGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    std::vector<uint64_t> locationLimits;
    auto valid = validateSourceGraph(graph, limits, &locationLimits);
    if (!valid)
        return fail(valid.error());
    if (extraLocations.size() > limits.maxSources)
        return fail("source location count limit exceeded");
    EncodedSourceGraph result;
    flat_hash_map<std::string, StringId> strings;
    flat_hash_map<std::string, SourceBlobId> blobs;
    std::map<std::pair<uint64_t, uint64_t>, LocationId> locations;
    auto string = [&](std::string_view text) {
        auto [it, inserted] = strings.emplace(std::string(text), StringId{strings.size() + 1});
        if (inserted)
            result.records.push_back(
                {RecordKind::StringBytes, it->second.value, encodeString(text)});
        return it->second;
    };
    auto blob = [&](std::string_view bytes) {
        auto [it, inserted] = blobs.emplace(std::string(bytes), SourceBlobId{blobs.size() + 1});
        if (inserted)
            result.records.push_back(
                {RecordKind::SourceBlob, it->second.value, encodeSourceBlob(bytes)});
        return it->second;
    };
    auto location = [&](SourceReference reference) -> nonstd::expected<LocationId, std::string> {
        if (!reference.source && !reference.offset)
            return LocationId{};
        bool noLocation = reference.source == UINT64_MAX && !reference.offset;
        if (!noLocation && (!reference.source || reference.source > graph.sources.size() ||
                            SourceLocation({}, reference.offset).offset() != reference.offset))
            return fail("invalid source location to encode");
        if (!noLocation && reference.offset > locationLimits[size_t(reference.source)])
            return fail("source location is outside source bounds");
        auto [it, inserted] = locations.emplace(std::pair{reference.source, reference.offset},
                                                LocationId{locations.size() + 1});
        if (inserted) {
            SourceLocationPayload payload{{noLocation ? 0 : reference.source},
                                          noLocation ? 0 : reference.offset,
                                          noLocation};
            result.records.push_back(
                {RecordKind::SourceLocation, it->second.value, encodeSourceLocation(payload)});
        }
        return it->second;
    };
    for (size_t i = 0; i < graph.libraries.size(); i++) {
        auto& library = graph.libraries[i];
        SourceLibraryPayload payload{
            string(library.name), int32_t(library.priority), library.isDefault, {}};
        for (auto& dir : library.includeDirs)
            payload.includeDirs.push_back(string(getU8Str(dir)));
        result.records.push_back({RecordKind::SourceLibrary, i + 1, encodeSourceLibrary(payload)});
    }
    for (size_t i = 0; i < graph.sources.size(); i++) {
        if (auto file = std::get_if<FileSourceRecord>(&graph.sources[i])) {
            auto& snapshot = file->snapshot;
            auto checked = SourceSnapshotAccess::validateFileSnapshot(snapshot);
            if (!checked)
                return fail(checked.error());
            auto kind = encodeKind(snapshot.kind);
            auto included = location(file->includedFrom);
            if (!kind || !included)
                return fail("invalid file source metadata");
            SourceOccurrencePayload payload;
            payload.blob = blob(snapshot.originalBytes);
            payload.name = string(snapshot.name);
            payload.fullPath = string(getU8Str(snapshot.fullPath));
            payload.directory = string(getU8Str(snapshot.directory));
            payload.includedFrom = *included;
            payload.library = {file->library};
            payload.sortKey = snapshot.sortKey;
            payload.kind = *kind;
            payload.appendSentinel = snapshot.appendSentinel;
            for (auto& directive : snapshot.lineDirectives) {
                payload.lineDirectives.push_back(
                    {string(directive.name), string(directive.writtenName), directive.lineInFile,
                     directive.lineOfDirective, directive.level});
            }
            for (auto& directive : snapshot.diagnosticDirectives) {
                auto severity = encodeSeverity(directive.severity);
                auto directiveKind = encodeDirective(directive.kind);
                if (!severity || !directiveKind)
                    return fail("invalid source diagnostic mapping");
                payload.diagnosticDirectives.push_back(
                    {string(directive.name), directive.offset, *severity, *directiveKind});
            }
            result.records.push_back(
                {RecordKind::SourceOccurrence, i + 1, encodeSourceOccurrence(payload)});
        }
        else {
            auto& macro = std::get<MacroSourceRecord>(graph.sources[i]);
            auto original = location(macro.original);
            auto start = location(macro.expansionStart);
            auto end = location(macro.expansionEnd);
            if (!original || !start || !end)
                return fail("invalid macro source metadata");
            result.records.push_back(
                {RecordKind::MacroExpansion, i + 1,
                 encodeMacroExpansion(
                     {*original, *start, *end, string(macro.name), macro.isArgument})});
        }
    }
    SourceRootsPayload roots;
    for (auto id : graph.roots)
        roots.roots.push_back({id});
    result.records.push_back({RecordKind::SourceRoots, 0, encodeSourceRoots(roots)});
    for (auto reference : extraLocations) {
        auto id = location(reference);
        if (!id)
            return fail(id.error());
        result.locations.push_back(*id);
    }
    return result;
}

nonstd::expected<SourceReference, std::string> DecodedSourceGraph::getLocation(
    LocationId id) const {
    if (!id.value)
        return SourceReference{};
    auto it = locations.find(id.value);
    if (it == locations.end())
        return nonstd::make_unexpected(std::string("unknown compiled unit location ID"));
    return it->second;
}

} // namespace slang::serialization::detail
