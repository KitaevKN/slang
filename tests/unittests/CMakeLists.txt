# ~~~
# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
# ~~~

add_executable(
  unittests
  analysis/AssertionAnalysisTests.cpp
  analysis/CaseAnalysisTests.cpp
  analysis/ConstraintAnalysisTests.cpp
  analysis/DFATests.cpp
  analysis/SensitivityTests.cpp
  analysis/TautologyTests.cpp
  analysis/MultiAssignTests.cpp
  analysis/PortAnalysisTests.cpp
  analysis/UnusedTests.cpp
  ast/AssertionTests.cpp
  ast/CheckerTests.cpp
  ast/ClassTests.cpp
  ast/ConfigTests.cpp
  ast/CoverTests.cpp
  ast/EvalTests.cpp
  ast/ExpressionTests.cpp
  ast/HierarchyTests.cpp
  ast/InterfaceTests.cpp
  ast/LookupTests.cpp
  ast/MemberTests.cpp
  ast/ParameterTests.cpp
  ast/PortTests.cpp
  ast/PrimitiveTests.cpp
  ast/ValuePathTests.cpp
  ast/SerializerTests.cpp
  ast/StatementTests.cpp
  ast/SubroutineTests.cpp
  ast/SystemFuncTests.cpp
  ast/TypeTests.cpp
  ast/WarningTests.cpp
  parsing/CSTSerializerTests.cpp
  parsing/DiagnosticTests.cpp
  parsing/ExpressionParsingTests.cpp
  parsing/LexerTests.cpp
  parsing/MemberParsingTests.cpp
  parsing/PreprocessorTests.cpp
  parsing/RewriterExpandTests.cpp
  parsing/VisitorTests.cpp
  parsing/StatementParsingTests.cpp
  parsing/SyntaxPrinterTests.cpp
  util/CommandLineTests.cpp
  util/IntervalMapTests.cpp
  util/NumericTests.cpp
  util/SmallVectorTests.cpp
  util/UtilTests.cpp
  serialization/IntegerCodecTests.cpp
  serialization/ContainerTests.cpp
  serialization/SourceGraphTests.cpp
  serialization/SourceGraphCodecTests.cpp
  serialization/SourceRecordTests.cpp
  serialization/TokenSnapshotTests.cpp
  serialization/WireEnumTests.cpp
  serialization/TokenRecordTests.cpp
  serialization/TokenValueCodecTests.cpp
  serialization/SyntaxSnapshotTests.cpp
  serialization/SyntaxRecordTests.cpp
  serialization/SyntaxGraphTests.cpp
  serialization/SyntaxGraphCodecTests.cpp
  serialization/ParserMetadataTests.cpp
  serialization/PreprocessorMetadataTests.cpp
  serialization/MetadataRecordTests.cpp
  serialization/SyntaxTreeSnapshotTests.cpp
  serialization/SyntaxTreeGraphTests.cpp
  serialization/SyntaxOptionsTests.cpp
  serialization/ReferenceTests.cpp
  serialization/DiagnosticCodecTests.cpp
  serialization/ConstantValueCodecTests.cpp
  serialization/ValueGraphTests.cpp
  serialization/RecordValueTableTests.cpp
  serialization/ScopeSnapshotTests.cpp
  serialization/CompilationUnitSnapshotTests.cpp
  serialization/DefinitionRegistrySnapshotTests.cpp
  serialization/DefinitionRegistryWireTests.cpp
  serialization/CompilationRegistrationSnapshotTests.cpp
  serialization/CompilationDiagnosticTests.cpp
  serialization/CompilationSyntaxSnapshotTests.cpp
  serialization/CompilationSyntaxWireTests.cpp
  serialization/RegistrationRecordTests.cpp
  serialization/RegistrationCodecTests.cpp
  serialization/AttributeSnapshotTests.cpp
  serialization/DeclaredTypeSnapshotTests.cpp
  serialization/DeclaredTypeRecordTests.cpp
  serialization/DeclaredTypeCodecTests.cpp
  serialization/DimensionCodecTests.cpp
  serialization/SymbolCodecTests.cpp
  serialization/AttributeRecordTests.cpp
  serialization/AttributeCodecTests.cpp
  serialization/PreallocatedContextTests.cpp
  serialization/ScopeRecordTests.cpp
  serialization/CompilationUnitRecordTests.cpp
  serialization/CompilationUnitCodecTests.cpp
  serialization/ParameterCodecTests.cpp
  serialization/DefinitionRecordTests.cpp
  serialization/DefinitionCodecTests.cpp
  serialization/ObjectTableTests.cpp
  serialization/RestoredSymbolTableTests.cpp
  serialization/BuiltinSymbolsTests.cpp
  serialization/BuiltinDeclaredTypesTests.cpp
  serialization/BuiltinSubroutinesTests.cpp
  serialization/SyntaxTreeRecordTests.cpp
  serialization/SemanticCaptureTests.cpp
  serialization/SemanticGraphRestoreTests.cpp
  serialization/SyntaxTreeRestoreTests.cpp
  serialization/SemanticRestoreTests.cpp
  serialization/VariableTests.cpp
  serialization/ClassPropertyTests.cpp
  serialization/ClassTypeSnapshotTests.cpp
  serialization/ClassTypeCodecTests.cpp
  serialization/PortTests.cpp
  serialization/NetTests.cpp
  serialization/FormalArgumentSnapshotTests.cpp
  serialization/FormalArgumentCodecTests.cpp
  serialization/SubroutineSnapshotTests.cpp
  serialization/MethodPrototypeCodecTests.cpp
  serialization/MethodPrototypeSnapshotTests.cpp
  serialization/SubroutineCodecTests.cpp
  serialization/StatementBlockTests.cpp
  serialization/NetTypeSnapshotTests.cpp
  serialization/NetTypeCodecTests.cpp
  serialization/NetTypeGraphTests.cpp
  serialization/ImportTests.cpp
  serialization/DeferredMemberTests.cpp
  serialization/PackageSnapshotTests.cpp
  serialization/PackageCodecTests.cpp
  serialization/EnumSnapshotTests.cpp
  serialization/EnumTypeSnapshotTests.cpp
  serialization/ArrayTypeSnapshotTests.cpp
  serialization/ArrayTypeRecordTests.cpp
  serialization/ArrayTypeCodecTests.cpp
  serialization/ArrayTypeGraphTests.cpp
  serialization/EnumTypeRecordTests.cpp
  serialization/EnumTypeCodecTests.cpp
  serialization/EnumTypeGraphTests.cpp
  serialization/EnumRecordTests.cpp
  serialization/EnumCodecTests.cpp
  serialization/EnumGraphTests.cpp
  serialization/CompilationEnumTests.cpp
  serialization/CompilationTypeStateTests.cpp
  serialization/CompilationTypeSnapshotTests.cpp
  serialization/CompilationVectorStateTests.cpp
  serialization/CompilationVectorSnapshotTests.cpp
  serialization/CompilationVectorGraphTests.cpp
  serialization/FieldTests.cpp
  serialization/StructUnionTypeSnapshotTests.cpp
  serialization/StructUnionTypeRecordTests.cpp
  serialization/ExpressionSnapshotTests.cpp
  serialization/ExpressionRecordTests.cpp
  serialization/ExpressionCodecTests.cpp
  serialization/LiteralSnapshotTests.cpp
  serialization/LiteralRecordTests.cpp
  serialization/LiteralGraphTests.cpp
  serialization/ExpressionIdentityTests.cpp
  serialization/InvalidExpressionTests.cpp
  serialization/ExpressionGraphTests.cpp
  serialization/InvalidExpressionGraphTests.cpp
  serialization/NamedValueSnapshotTests.cpp
  serialization/NamedValueCodecTests.cpp
  serialization/NamedValueGraphTests.cpp
  serialization/TypeExpressionSnapshotTests.cpp
  serialization/BinaryExpressionTests.cpp
  serialization/BinaryExpressionGraphTests.cpp
  serialization/UnaryExpressionTests.cpp
  serialization/UnaryExpressionGraphTests.cpp
  serialization/ConversionExpressionRecordsTests.cpp
  serialization/ConversionExpressionTests.cpp
  serialization/ConversionExpressionGraphTests.cpp
  serialization/ConditionalExpressionRecordsTests.cpp
  serialization/ConcatenationSnapshotTests.cpp
  serialization/ConcatenationRecordTests.cpp
  serialization/ConcatenationCodecTests.cpp
  serialization/SelectExpressionSnapshotTests.cpp
  serialization/SelectExpressionRecordTests.cpp
  serialization/ConcatSelectGraphTests.cpp
  serialization/MemberAccessExpressionSnapshotTests.cpp
  serialization/MemberAccessExpressionRecordTests.cpp
  serialization/MemberAccessExpressionGraphTests.cpp
  serialization/TaggedUnionExpressionSnapshotTests.cpp
  serialization/TaggedUnionExpressionRecordTests.cpp
  serialization/TaggedUnionExpressionGraphTests.cpp
  serialization/ConditionalExpressionTests.cpp
  serialization/ConditionalExpressionGraphTests.cpp
  serialization/AggregatePatternGraphTests.cpp
  serialization/PatternGraphTests.cpp
  serialization/PatternIdentityTests.cpp
  serialization/PatternValidationTests.cpp
  serialization/PatternSnapshotTests.cpp
  serialization/PatternRecordsTests.cpp
  serialization/PatternCodecTests.cpp
  serialization/PatternVarTests.cpp
  serialization/NominalTypeLimitTests.cpp
  serialization/MaterializedEnumGraphTests.cpp
  serialization/CompilationEnumGraphTests.cpp
  serialization/TransparentMemberTests.cpp
  serialization/ParameterSymbolSnapshotTests.cpp
    serialization/ParameterSymbolCodecTests.cpp
    serialization/TypeAliasSnapshotTests.cpp
    serialization/TypeAliasCodecTests.cpp
    serialization/ForwardingTypedefTests.cpp
    serialization/ForwardingTypedefGraphTests.cpp
    serialization/TypeParameterCodecTests.cpp
    serialization/TypeParameterSnapshotTests.cpp
  serialization/ScopeCodecTests.cpp
  diagnostics/WaiverTests.cpp
  DriverTests.cpp
  FileTests.cpp
  main.cpp
  Test.cpp)

target_include_directories(unittests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(unittests PRIVATE slang::slang Catch2::Catch2 fmt::fmt)
target_compile_definitions(unittests PRIVATE UNITTESTS)
set_source_files_properties(serialization/CompilationEnumGraphTests.cpp
                            serialization/LiteralGraphTests.cpp
                            serialization/NamedValueGraphTests.cpp
                            serialization/BinaryExpressionGraphTests.cpp
                            serialization/UnaryExpressionGraphTests.cpp
                            serialization/ConversionExpressionGraphTests.cpp
                            serialization/ConcatSelectGraphTests.cpp
                            serialization/MemberAccessExpressionGraphTests.cpp
                            serialization/TaggedUnionExpressionGraphTests.cpp
                            serialization/ConditionalExpressionGraphTests.cpp
                            PROPERTIES COMPILE_DEFINITIONS SLANG_SLCU_TEST_HOOKS)

if(SLANG_CI_BUILD)
  message("Running CI build")
  target_compile_definitions(unittests PRIVATE CI_BUILD)
endif()

if(CMAKE_SYSTEM_NAME MATCHES "Windows")
  target_sources(unittests PRIVATE ${PROJECT_SOURCE_DIR}/scripts/win32.manifest)
endif()

# Copy the data directory for running tests from the build folder and build the
# tests with a reference to that folder.

set(TEST_DATA_DEST "${CMAKE_CURRENT_BINARY_DIR}/data")

add_custom_command(
  TARGET unittests
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/data
          ${TEST_DATA_DEST})

add_custom_command(
  TARGET unittests
  POST_BUILD
  COMMAND
    ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/../regression
    ${CMAKE_CURRENT_BINARY_DIR}/../regression)

add_test(NAME unittests COMMAND unittests)

target_compile_definitions(unittests
                           PRIVATE "TEST_DATA_DIR=\"${TEST_DATA_DEST}/\"")

set_tests_properties(unittests PROPERTIES TIMEOUT 60)

add_test(
  NAME slcu_schema_generator
  COMMAND ${Python_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/serialization/test_schema_gen.py)

add_test(
  NAME slcu_compatibility_manifest
  COMMAND ${Python_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/serialization/test_manifest_gen.py)
add_test(
  NAME slcu_compatibility_flags
  COMMAND ${Python_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/serialization/test_manifest_flags.py)
add_test(
  NAME slcu_compatibility_build
  COMMAND ${Python_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/serialization/test_manifest_build.py)

add_test(
  NAME slcu_syntax_schema_generator
  COMMAND ${Python_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/serialization/test_syntax_schema_gen.py)

add_executable(slcu_process_roundtrip serialization/ProcessRoundTrip.cpp)
target_compile_definitions(slcu_process_roundtrip PRIVATE SLANG_SLCU_TEST_HOOKS)
target_link_libraries(slcu_process_roundtrip PRIVATE slang::slang)
if(CMAKE_SYSTEM_NAME MATCHES "Windows")
  target_sources(slcu_process_roundtrip PRIVATE ${PROJECT_SOURCE_DIR}/scripts/win32.manifest)
endif()
add_test(
  NAME slcu_process_roundtrip
  COMMAND ${Python_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/serialization/test_process_roundtrip.py
          $<TARGET_FILE:slcu_process_roundtrip>)
set_tests_properties(slcu_process_roundtrip PROPERTIES TIMEOUT 120)
