// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PrimitiveRecords.h"

#include "ArrayTypeRecords.h"
#include "AttributeRecords.h"
#include "BinaryExpressionCodec.h"
#include "BinaryIO.h"
#include "ClassPropertyRecords.h"
#include "ClassTypeRecords.h"
#include "CompilationDiagnosticState.h"
#include "CompilationEnumState.h"
#include "CompilationSyntaxRecords.h"
#include "CompilationTypeState.h"
#include "CompilationUnitRecords.h"
#include "CompilationVectorState.h"
#include "ConcatenationCodec.h"
#include "ConditionalExpressionRecords.h"
#include "ConstantValueCodec.h"
#include "ConversionExpressionRecords.h"
#include "DeclaredTypeRecords.h"
#include "DeferredMemberRecords.h"
#include "DefinitionRecords.h"
#include "DefinitionRegistryRecords.h"
#include "DiagnosticRecords.h"
#include "DimensionRecords.h"
#include "EnumRecords.h"
#include "EnumTypeRecords.h"
#include "FieldRecords.h"
#include "FormalArgumentRecords.h"
#include "ForwardingTypedefRecords.h"
#include "ImportRecords.h"
#include "InvalidExpressionCodec.h"
#include "LiteralRecords.h"
#include "MemberAccessExpressionCodec.h"
#include "MethodPrototypeRecords.h"
#include "NamedValueCodec.h"
#include "NetRecords.h"
#include "NetTypeRecords.h"
#include "PackageRecords.h"
#include "ParameterSymbolRecords.h"
#include "PatternRecords.h"
#include "PatternVarRecords.h"
#include "PortRecords.h"
#include "RegistrationRecords.h"
#include "ScopeRecords.h"
#include "SelectExpressionCodec.h"
#include "SourceRecords.h"
#include "StatementBlockRecords.h"
#include "StructUnionTypeRecords.h"
#include "SubroutineRecords.h"
#include "SyntaxOptionsRecords.h"
#include "SyntaxRecords.h"
#include "SyntaxTreeRecords.h"
#include "TaggedUnionExpressionCodec.h"
#include "TokenRecords.h"
#include "TransparentMemberCodec.h"
#include "TreeMetadataRecords.h"
#include "TypeAliasRecords.h"
#include "TypeExpressionCodec.h"
#include "TypeParameterRecords.h"
#include "UnaryExpressionCodec.h"
#include "VariableRecords.h"

#include "slang/serialization/CompiledUnitFormat.h"

namespace slang::serialization::detail {

namespace {

bool validateStringPayload(std::span<const byte> payload) {
    BinaryReader reader(payload);
    uint64_t length;
    return reader.read(length, 8) && length == reader.remaining();
}

bool validateIntegerRecord(std::span<const byte> payload) {
    return validateIntegerPayload(payload, SVInt::MAX_BITS) == IntegerDecodeError::None;
}

bool validateSourceBlobPayload(std::span<const byte> payload) {
    BinaryReader reader(payload);
    uint64_t length;
    std::span<const byte> digest, source;
    if (!reader.read(length, 8) || !reader.readBytes(32, digest) || length != reader.remaining() ||
        !reader.readBytes(length, source))
        return false;
    auto expected = computeDigest(source);
    for (size_t i = 0; i < expected.size(); i++) {
        if (std::to_integer<uint8_t>(digest[i]) != expected[i])
            return false;
    }
    return true;
}

#include "SlcuRecordRegistry.inc"

} // namespace

std::span<const RecordSchema> getRecordSchemas() {
    return recordSchemas;
}

std::vector<byte> encodeString(std::string_view value) {
    std::vector<byte> bytes;
    appendInteger(bytes, value.size(), 8);
    auto data = std::as_bytes(std::span(value));
    bytes.insert(bytes.end(), data.begin(), data.end());
    return bytes;
}

nonstd::expected<std::string, std::string> decodeString(std::span<const byte> payload) {
    if (!validateStringPayload(payload))
        return nonstd::make_unexpected(std::string("invalid compiled unit string payload"));
    return std::string(reinterpret_cast<const char*>(payload.data() + 8), payload.size() - 8);
}

std::vector<byte> encodeSourceBlob(std::string_view originalBytes) {
    std::vector<byte> bytes;
    appendInteger(bytes, originalBytes.size(), 8);
    const auto source = std::as_bytes(std::span(originalBytes));
    for (auto b : computeDigest(source))
        bytes.push_back(byte(b));
    bytes.insert(bytes.end(), source.begin(), source.end());
    return bytes;
}

nonstd::expected<std::string, std::string> decodeSourceBlob(std::span<const byte> payload) {
    if (!validateSourceBlobPayload(payload))
        return nonstd::make_unexpected(std::string("invalid compiled unit source blob"));
    return std::string(reinterpret_cast<const char*>(payload.data() + 40), payload.size() - 40);
}

} // namespace slang::serialization::detail
