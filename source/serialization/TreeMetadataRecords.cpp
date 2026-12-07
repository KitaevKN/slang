// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TreeMetadataRecords.h"

#include "RecordIO.h"

namespace slang::serialization::detail {
namespace {
bool readTree(std::span<const byte> payload, TreeMetadataPayload& value,
              std::span<const byte>& parser) {
    BinaryReader reader(payload);
    uint64_t size;
    return readId(reader, value.root) && readId(reader, value.library, true) &&
           readBool(reader, value.isLibraryUnit) && reader.readZeros(7) && reader.read(size, 8) &&
           reader.readBytes(size, parser) && !reader.remaining() &&
           validateParserMetadataPayload(parser);
}
} // namespace

bool validateTreeMetadataPayload(std::span<const byte> payload) {
    TreeMetadataPayload value;
    std::span<const byte> parser;
    return readTree(payload, value, parser);
}

nonstd::expected<std::vector<byte>, std::string> encodeTreeMetadata(
    const TreeMetadataPayload& value) {
    auto parser = encodeParserMetadata(value.parser);
    if (!parser)
        return nonstd::make_unexpected(parser.error());
    if (!value.root.value)
        return nonstd::make_unexpected("missing syntax tree root"s);
    std::vector<byte> bytes;
    writeId(bytes, value.root);
    writeId(bytes, value.library);
    appendInteger(bytes, value.isLibraryUnit, 1);
    appendInteger(bytes, 0, 7);
    appendInteger(bytes, parser->size(), 8);
    bytes.insert(bytes.end(), parser->begin(), parser->end());
    return bytes;
}

nonstd::expected<TreeMetadataPayload, std::string> decodeTreeMetadata(std::span<const byte> payload,
                                                                      uint64_t maxItems) {
    TreeMetadataPayload value;
    std::span<const byte> parser;
    if (!readTree(payload, value, parser))
        return nonstd::make_unexpected("invalid syntax tree metadata payload"s);
    auto decoded = decodeParserMetadata(parser, maxItems);
    if (!decoded)
        return nonstd::make_unexpected(decoded.error());
    value.parser = std::move(*decoded);
    return value;
}

} // namespace slang::serialization::detail
