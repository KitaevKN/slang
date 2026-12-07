// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SourceGraphCodec.h"
#include <array>
#include <limits>
#include <map>

#include "slang/diagnostics/Diagnostics.h"

namespace slang::serialization::detail {

nonstd::expected<DecodedSourceGraph, std::string> decodeSourceGraph(
    std::span<const byte> bytes, const ContainerLimits& containerLimits,
    const SourceGraphLimits& graphLimits) {
    auto view = RecordTableView::read(bytes, containerLimits, graphLimits.maxBytes);
    if (!view)
        return nonstd::make_unexpected(view.error());
    return decodeSourceGraph(*view, graphLimits);
}

nonstd::expected<DecodedSourceGraph, std::string> decodeSourceGraph(
    const RecordTableView& view, const SourceGraphLimits& graphLimits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto records = view.getRecords();
    size_t remaining = graphLimits.maxBytes;
    auto consume = [&](size_t amount) {
        if (amount > remaining)
            return false;
        remaining -= amount;
        return true;
    };
    if (records.size() > remaining / 128)
        return fail("source record allocation limit exceeded");
    consume(records.size() * 128);
    using RawSource = std::variant<SourceOccurrencePayload, MacroExpansionPayload>;
    std::map<uint64_t, RawSource> sources;
    std::map<uint64_t, SourceLocationPayload> locations;
    std::map<uint64_t, SourceLibraryPayload> libraries;
    flat_hash_map<uint64_t, std::string_view> strings;
    flat_hash_map<uint64_t, std::string_view> blobs;
    std::optional<SourceRootsPayload> roots;
    for (size_t i = 0; i < records.size(); i++) {
        auto& record = records[i];
        auto payload = view.getPayload(i);
        switch (RecordKind(record.kind)) {
            case RecordKind::StringBytes:
                strings.emplace(record.id,
                                std::string_view(reinterpret_cast<const char*>(payload.data() + 8),
                                                 payload.size() - 8));
                break;
            case RecordKind::SourceBlob:
                blobs.emplace(record.id,
                              std::string_view(reinterpret_cast<const char*>(payload.data() + 40),
                                               payload.size() - 40));
                break;
            case RecordKind::SourceOccurrence: {
                if (sources.size() == graphLimits.maxSources ||
                    (!consume(payload.size()) || !consume(sizeof(SourceOccurrencePayload))))
                    return fail("source occurrence allocation limit exceeded");
                auto value = decodeSourceOccurrence(payload, graphLimits.maxSources);
                if (!value)
                    return fail(value.error());
                sources.emplace(record.id, std::move(*value));
                break;
            }
            case RecordKind::MacroExpansion: {
                if (sources.size() == graphLimits.maxSources ||
                    !consume(sizeof(MacroExpansionPayload)))
                    return fail("macro source allocation limit exceeded");
                auto value = decodeMacroExpansion(payload);
                if (!value)
                    return fail(value.error());
                sources.emplace(record.id, *value);
                break;
            }
            case RecordKind::SourceLocation: {
                if (locations.size() == graphLimits.maxSources)
                    return fail("source location count limit exceeded");
                auto value = decodeSourceLocation(payload);
                if (!value)
                    return fail(value.error());
                locations.emplace(record.id, *value);
                break;
            }
            case RecordKind::SourceLibrary: {
                if (libraries.size() == graphLimits.maxSources ||
                    (!consume(payload.size()) || !consume(sizeof(SourceLibraryPayload))))
                    return fail("source library allocation limit exceeded");
                auto value = decodeSourceLibrary(payload, graphLimits.maxSources);
                if (!value)
                    return fail(value.error());
                libraries.emplace(record.id, std::move(*value));
                break;
            }
            case RecordKind::SourceRoots: {
                if (!consume(payload.size()))
                    return fail("source root allocation limit exceeded");
                auto value = decodeSourceRoots(payload, graphLimits.maxSources);
                if (!value)
                    return fail(value.error());
                roots = std::move(*value);
                break;
            }
            default:
                break; // Other registered components are validated by their readers.
        }
    }
    if (!roots)
        return fail("missing source roots record");
    for (auto& [id, location] : locations) {
        if (!location.noLocation && !sources.contains(location.source.value))
            return fail("source location targets a missing source");
    }
    std::string error;
    auto string = [&](StringId id, std::string& output) {
        auto it = strings.find(id.value);
        if (it == strings.end()) {
            error = "missing source string reference";
            return false;
        }
        if (!consume(it->second.size())) {
            error = "source string allocation limit exceeded";
            return false;
        }
        output.assign(it->second);
        return true;
    };
    auto path = [&](StringId id, std::filesystem::path& output) {
        auto it = strings.find(id.value);
        if (it == strings.end()) {
            error = "missing source path reference";
            return false;
        }
        if (it->second.size() > remaining / sizeof(std::filesystem::path::value_type)) {
            error = "source path allocation limit exceeded";
            return false;
        }
        consume(it->second.size() * sizeof(std::filesystem::path::value_type));
#if __cpp_exceptions
        try {
#endif
            output = std::filesystem::path(it->second);
#if __cpp_exceptions
        }
        catch (const std::filesystem::filesystem_error&) {
            error = "invalid source path encoding";
            return false;
        }
#endif
        return true;
    };
    DecodedSourceGraph result;
    flat_hash_map<uint64_t, uint64_t> libraryIds;
    for (auto& [id, value] : libraries) {
        if (!consume(sizeof(SourceLibrary)) ||
            value.includeDirs.size() > remaining / sizeof(std::filesystem::path))
            return fail("source library allocation limit exceeded");
        consume(value.includeDirs.size() * sizeof(std::filesystem::path));
        SourceLibrary library;
        if (!string(value.name, library.name))
            return fail(error);
        library.priority = value.priority;
        library.isDefault = value.isDefault;
        for (auto dir : value.includeDirs) {
            library.includeDirs.emplace_back();
            if (!path(dir, library.includeDirs.back()))
                return fail(error);
        }
        result.graph.libraries.push_back(std::move(library));
        libraryIds.emplace(id, result.graph.libraries.size());
    }
    auto wireLocation = [&](LocationId id) -> std::optional<SourceReference> {
        if (!id.value)
            return SourceReference{};
        auto it = locations.find(id.value);
        if (it == locations.end() || it->second.noLocation)
            return {};
        return SourceReference{it->second.source.value, it->second.offset};
    };
    struct Frame {
        uint64_t id;
        std::array<SourceReference, 3> references;
        size_t next = 0;
    };
    std::vector<Frame> stack;
    auto push = [&](uint64_t id) {
        auto it = sources.find(id);
        if (it == sources.end() || stack.size() >= graphLimits.maxDepth)
            return false;
        Frame frame{id, {}, 0};
        if (auto file = std::get_if<SourceOccurrencePayload>(&it->second)) {
            auto reference = wireLocation(file->includedFrom);
            if (!reference)
                return false;
            frame.references[0] = *reference;
        }
        else {
            auto& macro = std::get<MacroExpansionPayload>(it->second);
            std::array ids{macro.original, macro.expansionStart, macro.expansionEnd};
            for (size_t i = 0; i < ids.size(); i++) {
                auto reference = wireLocation(ids[i]);
                if (!reference || !reference->source)
                    return false;
                frame.references[i] = *reference;
            }
        }
        result.sourceIds.emplace(id, 0);
        stack.push_back(frame);
        return true;
    };
    for (auto& [id, unused] : sources) {
        if (result.sourceIds.contains(id))
            continue;
        if (!push(id))
            return fail("invalid source dependency or depth limit");
        while (!stack.empty()) {
            auto& frame = stack.back();
            if (frame.next != frame.references.size()) {
                auto reference = frame.references[frame.next++];
                if (!reference.source)
                    continue;
                auto it = result.sourceIds.find(reference.source);
                if (it != result.sourceIds.end()) {
                    if (!it->second)
                        return fail("cyclic compiled source provenance");
                }
                else if (!push(reference.source)) {
                    return fail("invalid source dependency or depth limit");
                }
                continue;
            }
            for (auto& reference : frame.references) {
                if (reference.source)
                    reference.source = result.sourceIds.at(reference.source);
            }
            auto& raw = sources.at(frame.id);
            if (auto file = std::get_if<SourceOccurrencePayload>(&raw)) {
                if (!consume(sizeof(FileSourceRecord)))
                    return fail("source occurrence allocation limit exceeded");
                FileSourceRecord value;
                value.includedFrom = frame.references[0];
                if (file->library.value) {
                    auto it = libraryIds.find(file->library.value);
                    if (it == libraryIds.end())
                        return fail("missing source library reference");
                    value.library = it->second;
                }
                auto blob = blobs.find(file->blob.value);
                if (blob == blobs.end())
                    return fail("missing source blob reference");
                if (!consume(blob->second.size()))
                    return fail("source blob expansion limit exceeded");
                auto& snapshot = value.snapshot;
                snapshot.originalBytes.assign(blob->second);
                if (!string(file->name, snapshot.name) ||
                    !path(file->fullPath, snapshot.fullPath) ||
                    !path(file->directory, snapshot.directory))
                    return fail(error);
                snapshot.sortKey = file->sortKey;
                snapshot.appendSentinel = file->appendSentinel;
                switch (file->kind) {
                    case SourceFileKind::Design:
                        snapshot.kind = SourceManager::BufferKind::DesignFile;
                        break;
                    case SourceFileKind::Library:
                        snapshot.kind = SourceManager::BufferKind::LibraryFile;
                        break;
                    case SourceFileKind::LibraryMap:
                        snapshot.kind = SourceManager::BufferKind::LibraryMap;
                        break;
                    case SourceFileKind::Include:
                        snapshot.kind = SourceManager::BufferKind::IncludeFile;
                        break;
                }
                for (auto& line : file->lineDirectives) {
                    if (!consume(sizeof(FileSnapshot::LineDirective)) ||
                        line.lineInFile > SIZE_MAX || line.lineOfDirective > SIZE_MAX)
                        return fail("source line directive limit exceeded");
                    FileSnapshot::LineDirective directive;
                    if (!string(line.name, directive.name) ||
                        !string(line.writtenName, directive.writtenName))
                        return fail(error);
                    directive.lineInFile = size_t(line.lineInFile);
                    directive.lineOfDirective = size_t(line.lineOfDirective);
                    directive.level = line.level;
                    snapshot.lineDirectives.push_back(std::move(directive));
                }
                constexpr std::array severities{DiagnosticSeverity::Ignored,
                                                DiagnosticSeverity::Note,
                                                DiagnosticSeverity::Warning,
                                                DiagnosticSeverity::Error,
                                                DiagnosticSeverity::Fatal};
                constexpr std::array kinds{SourceManager::DiagnosticDirectiveInfo::Mapping,
                                           SourceManager::DiagnosticDirectiveInfo::WaiverBegin,
                                           SourceManager::DiagnosticDirectiveInfo::WaiverEnd};
                for (auto& diagnostic : file->diagnosticDirectives) {
                    if (!consume(sizeof(FileSnapshot::DiagnosticDirective)) ||
                        diagnostic.offset > SIZE_MAX)
                        return fail("source diagnostic directive limit exceeded");
                    FileSnapshot::DiagnosticDirective directive;
                    if (!string(diagnostic.name, directive.name))
                        return fail(error);
                    directive.offset = size_t(diagnostic.offset);
                    directive.severity = severities[size_t(diagnostic.severity)];
                    directive.kind = kinds[size_t(diagnostic.kind)];
                    snapshot.diagnosticDirectives.push_back(std::move(directive));
                }
                auto valid = SourceSnapshotAccess::validateFileSnapshot(snapshot);
                if (!valid)
                    return fail(valid.error());
                result.graph.sources.emplace_back(std::move(value));
            }
            else {
                if (!consume(sizeof(MacroSourceRecord)))
                    return fail("macro source allocation limit exceeded");
                auto& macro = std::get<MacroExpansionPayload>(raw);
                MacroSourceRecord value{frame.references[0],
                                        frame.references[1],
                                        frame.references[2],
                                        {},
                                        macro.isArgument};
                if (!string(macro.name, value.name))
                    return fail(error);
                result.graph.sources.emplace_back(std::move(value));
            }
            result.sourceIds.at(frame.id) = result.graph.sources.size();
            stack.pop_back();
        }
    }
    for (auto id : roots->roots) {
        auto it = result.sourceIds.find(id.value);
        if (it == result.sourceIds.end())
            return fail("missing root source reference");
        result.graph.roots.push_back(it->second);
    }
    std::vector<uint64_t> bounds;
    auto valid = validateSourceGraph(result.graph, graphLimits, &bounds);
    if (!valid)
        return fail(valid.error());
    for (auto& [id, location] : locations) {
        SourceReference reference{UINT64_MAX, 0};
        if (!location.noLocation) {
            reference = {result.sourceIds.at(location.source.value), location.offset};
            if (reference.offset > bounds[size_t(reference.source)])
                return fail("source location offset out of bounds");
        }
        result.locations.emplace(id, reference);
    }
    result.libraryIds = std::move(libraryIds);
    return result;
}

} // namespace slang::serialization::detail
