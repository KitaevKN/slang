// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "MetadataRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"
#include "TimeScaleIO.h"

namespace slang::serialization::detail {
namespace {
bool readParser(std::span<const byte> payload, ParserMetadataPayload* result, uint64_t budget) {
    BinaryReader reader(payload);
    ParserMetadataPayload value;
    uint64_t flags, count;
    if (!reader.read(flags, 4) || flags > 3 || !reader.readZeros(4) ||
        !readId(reader, value.eofToken) || !budget)
        return false;
    budget--;
    value.hasDefparams = (flags & 1) != 0;
    value.hasBindDirectives = (flags & 2) != 0;
    if (!readCount(reader, count, 40, budget))
        return false;
    if (result)
        value.nodeMeta.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        ParserMetadataPayload::Node node;
        uint64_t net, drive;
        bool hasTimeScale;
        TimeScale timeScale;
        if (!readId(reader, node.syntax) || !reader.read(net, 4) || !reader.read(drive, 4) ||
            !WireEnum<parsing::TokenKind>::decode(uint32_t(net)) ||
            !WireEnum<parsing::TokenKind>::decode(uint32_t(drive)) ||
            !readBool(reader, node.cellDefine) || !readBool(reader, hasTimeScale) ||
            !reader.readZeros(6) || !readTimeValue(reader, timeScale.base, hasTimeScale) ||
            !readTimeValue(reader, timeScale.precision, hasTimeScale))
            return false;
        node.defaultNetType = uint32_t(net);
        node.unconnectedDrive = uint32_t(drive);
        if (hasTimeScale)
            node.timeScale = timeScale;
        if (result)
            value.nodeMeta.push_back(node);
    }
    for (auto list : {&value.decls, &value.refs, &value.enumTypes}) {
        if (!readCount(reader, count, 8, budget))
            return false;
        if (result)
            list->reserve(size_t(count));
        for (uint64_t i = 0; i < count; i++) {
            SyntaxId id;
            if (!readId(reader, id))
                return false;
            if (result)
                list->push_back(id);
        }
    }
    if (reader.remaining())
        return false;
    if (result)
        *result = std::move(value);
    return true;
}

struct IncludeRecord {
    SyntaxId syntax;
    StringId path;
    SourceId buffer;
    bool isSystem = false;
};
struct PreprocessorRecord {
    std::vector<SyntaxId> definedMacros;
    std::vector<IncludeRecord> includes;
    std::vector<PreprocessorMetadataPayload::MacroRef> refs;
    std::vector<SourceId> sources;
};

bool readPreprocessor(std::span<const byte> payload, PreprocessorRecord* result, uint64_t budget) {
    BinaryReader reader(payload);
    PreprocessorRecord value;
    uint64_t count;
    auto readIds = [&](auto& ids) {
        if (!readCount(reader, count, 8, budget))
            return false;
        if (result)
            ids.reserve(size_t(count));
        for (uint64_t i = 0; i < count; i++) {
            typename std::remove_reference_t<decltype(ids)>::value_type id;
            if (!readId(reader, id))
                return false;
            if (result)
                ids.push_back(id);
        }
        return true;
    };
    if (!readIds(value.definedMacros) || !readCount(reader, count, 32, budget))
        return false;
    if (result)
        value.includes.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        IncludeRecord include;
        if (!readId(reader, include.syntax) || !readId(reader, include.path) ||
            !readId(reader, include.buffer, true) || !readBool(reader, include.isSystem) ||
            !reader.readZeros(7))
            return false;
        if (result)
            value.includes.push_back(include);
    }
    if (!readCount(reader, count, 16, budget))
        return false;
    if (result)
        value.refs.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        PreprocessorMetadataPayload::MacroRef ref;
        if (!readId(reader, ref.syntax) || !readId(reader, ref.definition))
            return false;
        if (result)
            value.refs.push_back(ref);
    }
    if (!readIds(value.sources) || reader.remaining())
        return false;
    if (result)
        *result = std::move(value);
    return true;
}
} // namespace

bool validateParserMetadataPayload(std::span<const byte> payload) {
    return readParser(payload, nullptr, UINT64_MAX);
}

nonstd::expected<std::vector<byte>, std::string> encodeParserMetadata(
    const ParserMetadataPayload& value) {
    std::vector<byte> bytes;
    appendInteger(bytes, uint32_t(value.hasDefparams) | (uint32_t(value.hasBindDirectives) << 1),
                  4);
    appendInteger(bytes, 0, 4);
    writeId(bytes, value.eofToken);
    appendInteger(bytes, value.nodeMeta.size(), 8);
    for (auto& node : value.nodeMeta) {
        writeId(bytes, node.syntax);
        appendInteger(bytes, node.defaultNetType, 4);
        appendInteger(bytes, node.unconnectedDrive, 4);
        appendInteger(bytes, node.cellDefine, 1);
        appendInteger(bytes, node.timeScale.has_value(), 1);
        appendInteger(bytes, 0, 6);
        if (!writeTimeScale(bytes, node.timeScale))
            return nonstd::make_unexpected("invalid metadata time scale"s);
    }
    for (auto list : {&value.decls, &value.refs, &value.enumTypes}) {
        appendInteger(bytes, list->size(), 8);
        for (auto id : *list)
            writeId(bytes, id);
    }
    if (!validateParserMetadataPayload(bytes))
        return nonstd::make_unexpected("invalid parser metadata payload"s);
    return bytes;
}

nonstd::expected<ParserMetadataPayload, std::string> decodeParserMetadata(
    std::span<const byte> payload, uint64_t maxItems) {
    ParserMetadataPayload result;
    // Check the whole payload before allocating any counted array.
    if (!readParser(payload, nullptr, maxItems) || !readParser(payload, &result, maxItems))
        return nonstd::make_unexpected("invalid parser metadata payload or limit"s);
    return result;
}

bool validatePreprocessorMetadataPayload(std::span<const byte> payload) {
    return readPreprocessor(payload, nullptr, UINT64_MAX);
}

nonstd::expected<std::vector<byte>, std::string> encodePreprocessorMetadata(
    const PreprocessorMetadataPayload& value,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString) {
    std::vector<byte> bytes;
    appendInteger(bytes, value.definedMacros.size(), 8);
    for (auto id : value.definedMacros)
        writeId(bytes, id);
    appendInteger(bytes, value.includeDirectives.size(), 8);
    for (auto& include : value.includeDirectives) {
        auto path = internString(include.path);
        if (!path)
            return nonstd::make_unexpected(path.error());
        writeId(bytes, include.syntax);
        writeId(bytes, *path);
        writeId(bytes, include.buffer);
        appendInteger(bytes, include.isSystem, 1);
        appendInteger(bytes, 0, 7);
    }
    appendInteger(bytes, value.macroRefs.size(), 8);
    for (auto& ref : value.macroRefs) {
        writeId(bytes, ref.syntax);
        writeId(bytes, ref.definition);
    }
    appendInteger(bytes, value.sourceBufferIds.size(), 8);
    for (auto id : value.sourceBufferIds)
        writeId(bytes, id);
    if (!validatePreprocessorMetadataPayload(bytes))
        return nonstd::make_unexpected("invalid preprocessor metadata payload"s);
    return bytes;
}

nonstd::expected<PreprocessorMetadataPayload, std::string> decodePreprocessorMetadata(
    std::span<const byte> payload,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    uint64_t maxItems, uint64_t maxBytes) {
    PreprocessorRecord record;
    if (!readPreprocessor(payload, nullptr, maxItems) ||
        !readPreprocessor(payload, &record, maxItems))
        return nonstd::make_unexpected("invalid preprocessor metadata payload or limit"s);
    PreprocessorMetadataPayload result;
    result.definedMacros = std::move(record.definedMacros);
    result.macroRefs = std::move(record.refs);
    result.sourceBufferIds = std::move(record.sources);
    result.includeDirectives.reserve(record.includes.size());
    for (auto& include : record.includes) {
        auto path = resolveString(include.path);
        if (!path)
            return nonstd::make_unexpected(path.error());
        if (path->size() > maxBytes)
            return nonstd::make_unexpected("preprocessor metadata text limit exceeded"s);
        maxBytes -= path->size();
        result.includeDirectives.push_back(
            {include.syntax, std::string(*path), include.buffer, include.isSystem});
    }
    return result;
}

} // namespace slang::serialization::detail
