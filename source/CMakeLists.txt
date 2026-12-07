# ~~~
# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
# ~~~

# -------- Generate code

# Generate diagnostic headers
add_custom_command(
  COMMAND
    ${Python_EXECUTABLE} ${SCRIPTS_DIR}/diagnostic_gen.py --outDir
    ${CMAKE_CURRENT_BINARY_DIR} --srcDir ${CMAKE_CURRENT_SOURCE_DIR} --incDir
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/slang --diagnostics
    ${SCRIPTS_DIR}/diagnostics.txt
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/AllDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/CompilationDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/ConstEvalDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/DeclarationsDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/DriverDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/ExpressionsDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/GeneralDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/LexerDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/LookupDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/MetaDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/NumericDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/ParserDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/PreprocessorDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/StatementsDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/SysFuncsDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/TypesDiags.h
         ${CMAKE_CURRENT_BINARY_DIR}/DiagCode.cpp
  DEPENDS ${SCRIPTS_DIR}/diagnostic_gen.py ${SCRIPTS_DIR}/diagnostics.txt
  COMMENT "Generating diagnostics")

# Generate syntax headers and sources
add_custom_command(
  COMMAND ${Python_EXECUTABLE} ${SCRIPTS_DIR}/syntax_gen.py --dir
          ${CMAKE_CURRENT_BINARY_DIR} --syntax ${SCRIPTS_DIR}/syntax.txt
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/slang/syntax/AllSyntax.h
         ${CMAKE_CURRENT_BINARY_DIR}/AllSyntax.cpp
         ${CMAKE_CURRENT_BINARY_DIR}/SyntaxClone.cpp
         ${CMAKE_CURRENT_BINARY_DIR}/slang/syntax/SyntaxKind.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/syntax/SyntaxFwd.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/syntax/CSTJsonVisitorGen.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/parsing/TokenKind.h
         ${CMAKE_CURRENT_BINARY_DIR}/slang/parsing/KnownSystemName.h
         ${CMAKE_CURRENT_BINARY_DIR}/TokenKind.cpp
         ${CMAKE_CURRENT_BINARY_DIR}/KnownSystemName.cpp
  DEPENDS ${SCRIPTS_DIR}/syntax_gen.py ${SCRIPTS_DIR}/syntax.txt
          ${SCRIPTS_DIR}/triviakinds.txt ${SCRIPTS_DIR}/tokenkinds.txt
          ${SCRIPTS_DIR}/systemnames.txt
  COMMENT "Generating syntax")

# Generate native syntax restore hooks from the existing syntax definitions.
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/SlcuSyntaxSnapshot.inc
  COMMAND ${Python_EXECUTABLE} ${SCRIPTS_DIR}/slcu_syntax_gen.py
          --syntax-dir ${SCRIPTS_DIR} --out ${CMAKE_CURRENT_BINARY_DIR}/SlcuSyntaxSnapshot.inc
  DEPENDS ${SCRIPTS_DIR}/slcu_syntax_gen.py ${SCRIPTS_DIR}/syntax_gen.py
          ${SCRIPTS_DIR}/syntax.txt
  COMMENT "Generating SLCU native syntax restoration")

# Generate the single-source SLCU kind registry.
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/SlcuRecordKind.h
         ${CMAKE_CURRENT_BINARY_DIR}/SlcuRecordRegistry.inc
         ${CMAKE_CURRENT_BINARY_DIR}/SlcuWireEnums.h
  COMMAND ${Python_EXECUTABLE} ${SCRIPTS_DIR}/slcu_schema_gen.py
          --schema ${SCRIPTS_DIR}/slcu-schema.json --out ${CMAKE_CURRENT_BINARY_DIR}
  DEPENDS ${SCRIPTS_DIR}/slcu_schema_gen.py ${SCRIPTS_DIR}/slcu-schema.json
  COMMENT "Generating SLCU record schema")

# Generate version header
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/util/VersionInfo.cpp.in
               ${CMAKE_CURRENT_BINARY_DIR}/VersionInfo.cpp @ONLY)

# -------- Primary library target
add_library(
  slang_slang
  ${CMAKE_CURRENT_BINARY_DIR}/AllSyntax.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/SyntaxClone.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/DiagCode.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/TokenKind.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/KnownSystemName.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/VersionInfo.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/AllDiags.h
  analysis/AbstractFlowAnalysis.cpp
  analysis/AnalysisManager.cpp
  analysis/AnalyzedAssertion.cpp
  analysis/AnalyzedProcedure.cpp
  analysis/CaseDecisionDag.cpp
  analysis/ClockInference.cpp
  analysis/DataFlowAnalysis.cpp
  analysis/DFAResults.cpp
  analysis/DriverTracker.cpp
  analysis/TautologicalCompare.cpp
  analysis/ValueDriver.cpp
  diagnostics/DiagnosticClient.cpp
  diagnostics/DiagnosticEngine.cpp
  diagnostics/Diagnostics.cpp
  diagnostics/JsonDiagnosticClient.cpp
  diagnostics/StderrDiagnosticClient.cpp
  diagnostics/TextDiagnosticClient.cpp
  diagnostics/WaiverManager.cpp
  driver/CompatSettings.cpp
  driver/Driver.cpp
  driver/MemoryStats.cpp
  driver/SourceLoader.cpp
  driver/UserDefinedSubroutine.cpp
  numeric/ConstantValue.cpp
  numeric/SVInt.cpp
  numeric/Time.cpp
  serialization/IntegerCodec.cpp
  serialization/CompiledUnitContainer.cpp
  serialization/CompilerCompatibility.cpp
  serialization/RecordReader.cpp
  serialization/RecordWriter.cpp
  serialization/PrimitiveRecords.cpp
  serialization/SourceSnapshot.cpp
  serialization/SourceGraph.cpp
  serialization/SourceGraphCodec.cpp
  serialization/SourceGraphReader.cpp
  serialization/SourceRecords.cpp
  serialization/TokenSnapshot.cpp
  serialization/TokenRecords.cpp
  serialization/TokenValueCodec.cpp
  serialization/SyntaxSnapshot.cpp
  serialization/SyntaxRecords.cpp
  serialization/SyntaxValueCodec.cpp
  serialization/SyntaxGraph.cpp
  serialization/SyntaxGraphCapture.cpp
  serialization/SyntaxGraphCodec.cpp
  serialization/SyntaxGraphReader.cpp
  serialization/ParserMetadataCodec.cpp
  serialization/PreprocessorMetadataCodec.cpp
  serialization/MetadataRecords.cpp
  serialization/SyntaxTreeSnapshot.cpp
  serialization/TreeMetadataRecords.cpp
  serialization/SyntaxTreeGraph.cpp
  serialization/SyntaxTreeGraphCapture.cpp
  serialization/SyntaxTreeGraphCodec.cpp
  serialization/SyntaxOptions.cpp
  serialization/SyntaxOptionsRecords.cpp
  serialization/RecordStringTable.cpp
  serialization/References.cpp
  serialization/DiagnosticCodec.cpp
  serialization/DiagnosticRecords.cpp
  serialization/ConstantValueCodec.cpp
  serialization/ValueGraph.cpp
  serialization/RecordValueTable.cpp
  serialization/ScopeSnapshot.cpp
  serialization/ScopeRecords.cpp
  serialization/ScopeCodec.cpp
  serialization/DefinitionRegistrySnapshot.cpp
  serialization/DefinitionRegistryRecords.cpp
  serialization/DefinitionRegistryCodec.cpp
  serialization/CompilationRegistrationSnapshot.cpp
  serialization/RegistrationRecords.cpp
  serialization/RegistrationCodec.cpp
  serialization/CompilationDiagnosticState.cpp
  serialization/CompilationSyntaxRecords.cpp
  serialization/CompilationSyntaxCodec.cpp
  serialization/AttributeSnapshot.cpp
  serialization/AttributeRecords.cpp
  serialization/AttributeCodec.cpp
  serialization/SymbolSnapshot.cpp
  serialization/SymbolRecords.cpp
  serialization/SymbolCodec.cpp
  serialization/DeclaredTypeSnapshot.cpp
  serialization/DeclaredTypeRecords.cpp
  serialization/DeclaredTypeCodec.cpp
  serialization/DimensionRecords.cpp
  serialization/DimensionCodec.cpp
  serialization/CompilationUnitSnapshot.cpp
  serialization/CompilationUnitRecords.cpp
  serialization/CompilationUnitCodec.cpp
  serialization/ParameterRecords.cpp
  serialization/ParameterCodec.cpp
  serialization/DefinitionRecords.cpp
  serialization/DefinitionCodec.cpp
  serialization/ObjectTable.cpp
  serialization/RestoredSymbolTable.cpp
  serialization/BuiltinSymbols.cpp
  serialization/BuiltinDeclaredTypes.cpp
  serialization/BuiltinSubroutines.cpp
  serialization/SyntaxTreeRecords.cpp
  serialization/SyntaxTreeCodec.cpp
  serialization/SyntaxTreeCapture.cpp
  serialization/SyntaxTreeRestore.cpp
  serialization/SemanticCapture.cpp
  serialization/SemanticGraphCapture.cpp
  serialization/SemanticGraphRestore.cpp
  serialization/SemanticRestore.cpp
  serialization/VariableRecords.cpp
  serialization/VariableCodec.cpp
  serialization/ClassPropertyRecords.cpp
  serialization/ClassPropertyCodec.cpp
  serialization/FormalArgumentRecords.cpp
  serialization/FormalArgumentCodec.cpp
  serialization/SubroutineSnapshot.cpp
  serialization/MethodPrototypeSnapshot.cpp
  serialization/MethodPrototypeRecords.cpp
  serialization/MethodPrototypeCodec.cpp
  serialization/SubroutineRecords.cpp
  serialization/SubroutineCodec.cpp
  serialization/StatementBlockSnapshot.cpp
  serialization/StatementBlockRecords.cpp
  serialization/StatementBlockCodec.cpp
  serialization/PortSnapshot.cpp
  serialization/PortRecords.cpp
  serialization/PortCodec.cpp
  serialization/NetSnapshot.cpp
  serialization/NetTypeSnapshot.cpp
  serialization/NetTypeRecords.cpp
  serialization/NetTypeCodec.cpp
  serialization/NetTypeGraph.cpp
  serialization/NetRecords.cpp
  serialization/NetCodec.cpp
  serialization/ValueSymbolCodec.cpp
  serialization/ImportSnapshot.cpp
  serialization/ImportRecords.cpp
  serialization/ImportCodec.cpp
  serialization/DeferredMemberRecords.cpp
  serialization/DeferredMemberCodec.cpp
  serialization/PackageSnapshot.cpp
  serialization/PackageRecords.cpp
  serialization/PackageCodec.cpp
  serialization/EnumSnapshot.cpp
  serialization/EnumTypeSnapshot.cpp
  serialization/ArrayTypeSnapshot.cpp
  serialization/ArrayTypeRecords.cpp
  serialization/ArrayTypeCodec.cpp
  serialization/EnumTypeRecords.cpp
  serialization/EnumTypeCodec.cpp
  serialization/EnumRecords.cpp
  serialization/EnumCodec.cpp
  serialization/EnumGraph.cpp
  serialization/CompilationEnumState.cpp
  serialization/CompilationTypeState.cpp
  serialization/CompilationTypeSnapshot.cpp
  serialization/CompilationVectorState.cpp
  serialization/CompilationVectorSnapshot.cpp
  serialization/FieldRecords.cpp
  serialization/FieldCodec.cpp
  serialization/StructUnionTypeSnapshot.cpp
  serialization/StructUnionTypeRecords.cpp
  serialization/StructUnionTypeCodec.cpp
  serialization/StructUnionTypeGraph.cpp
  serialization/ExpressionSnapshot.cpp
  serialization/LiteralSnapshot.cpp
  serialization/LiteralRecords.cpp
  serialization/LiteralCodec.cpp
  serialization/InvalidExpressionCodec.cpp
  serialization/NamedValueSnapshot.cpp
  serialization/NamedValueCodec.cpp
  serialization/TypeExpressionSnapshot.cpp
  serialization/TypeExpressionCodec.cpp
  serialization/BinaryExpressionCodec.cpp
  serialization/UnaryExpressionCodec.cpp
  serialization/ConversionExpressionRecords.cpp
  serialization/ConversionExpressionSnapshot.cpp
  serialization/ConversionExpressionCodec.cpp
  serialization/ConditionalExpressionRecords.cpp
  serialization/ConditionalExpressionSnapshot.cpp
  serialization/ConcatenationSnapshot.cpp
  serialization/ConcatenationRecords.cpp
  serialization/ConcatenationCodec.cpp
  serialization/SelectExpressionSnapshot.cpp
  serialization/SelectExpressionRecords.cpp
  serialization/SelectExpressionCodec.cpp
  serialization/MemberAccessExpressionSnapshot.cpp
  serialization/MemberAccessExpressionCodec.cpp
  serialization/TaggedUnionExpressionSnapshot.cpp
  serialization/TaggedUnionExpressionCodec.cpp
  serialization/ConditionalExpressionCodec.cpp
  serialization/PatternSnapshot.cpp
  serialization/PatternRecords.cpp
  serialization/PatternCodec.cpp
  serialization/PatternVarRecords.cpp
  serialization/PatternVarCodec.cpp
  serialization/PatternVarGraph.cpp
  serialization/LinkedListGraph.cpp
  serialization/ExpressionGraph.cpp
  serialization/ExpressionRecords.cpp
  serialization/ExpressionCodec.cpp
  serialization/TransparentMemberCodec.cpp
  serialization/ParameterSymbolSnapshot.cpp
  serialization/ParameterSymbolRecords.cpp
  serialization/ParameterSymbolCodec.cpp
  serialization/TypeSnapshot.cpp
  serialization/ClassTypeSnapshot.cpp
  serialization/ClassTypeRecords.cpp
  serialization/ClassTypeCodec.cpp
  serialization/ClassTypeGraph.cpp
  serialization/TypeAliasSnapshot.cpp
  serialization/TypeAliasRecords.cpp
  serialization/TypeAliasCodec.cpp
  serialization/ForwardingTypedefSnapshot.cpp
  serialization/ForwardingTypedefRecords.cpp
  serialization/ForwardingTypedefCodec.cpp
  serialization/ForwardingTypedefGraph.cpp
  serialization/TypeParameterRecords.cpp
  serialization/TypeParameterCodec.cpp
  serialization/TypeParameterSnapshot.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/SlcuSyntaxSnapshot.inc
  ${CMAKE_CURRENT_BINARY_DIR}/SlcuRecordKind.h
  ${CMAKE_CURRENT_BINARY_DIR}/SlcuRecordRegistry.inc
  ${CMAKE_CURRENT_BINARY_DIR}/SlcuWireEnums.h
  parsing/Lexer.cpp
  parsing/LexerFacts.cpp
  parsing/NumberParser.cpp
  parsing/Parser.cpp
  parsing/Parser_expressions.cpp
  parsing/Parser_members.cpp
  parsing/Parser_statements.cpp
  parsing/ParserBase.cpp
  parsing/ParserMetadata.cpp
  parsing/Preprocessor.cpp
  parsing/Preprocessor_macros.cpp
  parsing/Preprocessor_pragmas.cpp
  parsing/Token.cpp
  syntax/CSTSerializer.cpp
  syntax/SyntaxFacts.cpp
  syntax/SyntaxNode.cpp
  syntax/SyntaxPrinter.cpp
  syntax/SyntaxTree.cpp
  syntax/SyntaxRewriter.cpp
  text/CharInfo.cpp
  text/Glob.cpp
  text/Json.cpp
  text/SourceLocation.cpp
  text/SourceManager.cpp
  text/SourceSnippet.cpp
  util/BumpAllocator.cpp
  util/CommandLine.cpp
  util/Fmt.cpp
  util/IntervalMap.cpp
  util/OS.cpp
  util/SmallVector.cpp
  util/String.cpp
  util/ThreadPool.cpp
  util/TimeTrace.cpp
  util/Util.cpp)

add_subdirectory(ast)

include(${PROJECT_SOURCE_DIR}/cmake/SlcuCompatibility.cmake)
if(SLANG_USE_SYSTEM_FMT)
  slang_manifest_header_dependency(slcu_fmt_headers fmt::fmt fmt)
else()
  slang_manifest_header_dependency(slcu_fmt_headers fmt::fmt-header-only fmt)
endif()
slang_manifest_header_dependency(slcu_toml_headers tomlplusplus::tomlplusplus "toml++")
if(SLANG_USE_SYSTEM_BOOST)
  slang_manifest_header_dependency(slcu_boost_headers Boost::headers boost)
else()
  set(slcu_boost_headers "${boost_regex_SOURCE_DIR}/include/boost")
endif()

# The manifest helper classifies global and per-configuration compiler options.
# Allocation and thread selection do not change the stored semantic model.
slang_add_compatibility_manifest(
  slang_slang ROOT "${PROJECT_SOURCE_DIR}" OUTPUT "${CMAKE_CURRENT_BINARY_DIR}"
  FEATURES "language=c++20" "compiler=${CMAKE_CXX_COMPILER_ID}-${CMAKE_CXX_COMPILER_VERSION}"
           "system=${CMAKE_SYSTEM_NAME}" "processor=${CMAKE_SYSTEM_PROCESSOR}"
           "byte-order=${CMAKE_CXX_BYTE_ORDER}" "word-bytes=${CMAKE_SIZEOF_VOID_P}"
           "fuzz=${SLANG_FUZZ_TARGET}"
  DEPENDENCIES "fmt=${slcu_fmt_headers}" "boost=${slcu_boost_headers}"
               "tomlplusplus=${slcu_toml_headers}")

# Observe native construction only in test builds, without changing production
# objects or making test hooks part of the installed API.
if(SLANG_INCLUDE_TESTS)
  target_sources(slang_slang PRIVATE serialization/ConstructionCounters.cpp)
  set_property(SOURCE
    parsing/Parser.cpp
    parsing/Lexer.cpp
    parsing/Preprocessor.cpp
    parsing/ParserMetadata.cpp
    ast/Compilation.cpp
    ast/Scope.cpp
    ast/types/AllTypes.cpp
    ast/expressions/LiteralExpressions.cpp
    ast/expressions/MiscExpressions.cpp
    ast/expressions/OperatorExpressions.cpp
    ast/expressions/SelectExpressions.cpp
    ast/expressions/ConversionExpression.cpp
    ast/Patterns.cpp
    ast/symbols/CompilationUnitSymbols.cpp
    ast/symbols/VariableSymbols.cpp
    ast/symbols/ParameterSymbols.cpp
    text/SourceManager.cpp
    serialization/ConstructionCounters.cpp
    serialization/SymbolSnapshot.cpp
    serialization/ExpressionSnapshot.cpp
    serialization/CompilationRegistrationSnapshot.cpp
    APPEND PROPERTY COMPILE_DEFINITIONS SLANG_SLCU_TEST_HOOKS)
endif()

add_library(slang::slang ALIAS slang_slang)
set_target_properties(
  slang_slang
  PROPERTIES CXX_VISIBILITY_PRESET hidden
             VISIBILITY_INLINES_HIDDEN YES
             VERSION ${PROJECT_VERSION}
             SOVERSION ${PROJECT_VERSION_MAJOR}
             EXPORT_NAME slang
             OUTPUT_NAME ${SLANG_LIB_NAME})

# Compile options
target_compile_options(slang_slang PRIVATE ${SLANG_WARN_FLAGS})
target_compile_definitions(slang_slang PUBLIC $<$<CONFIG:Debug>:SLANG_DEBUG>)
target_compile_features(slang_slang PUBLIC cxx_std_20)

# Include directories
target_include_directories(
  slang_slang
  PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include/>"
         "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>"
         "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_include_directories(
  slang_slang SYSTEM
  PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../external/>")

# Link libraries
target_link_libraries(slang_slang PUBLIC Boost::headers)
target_link_libraries(slang_slang PRIVATE ${tomlplusplus_target} ${fmt_target})

if(SLANG_USE_SYSTEM_BOOST)
  target_compile_definitions(slang_slang PUBLIC SLANG_USE_SYSTEM_BOOST)
endif()

if(SLANG_USE_THREADS)
  find_package(Threads REQUIRED)
  target_link_libraries(slang_slang PUBLIC ${CMAKE_THREAD_LIBS_INIT})
  target_compile_definitions(slang_slang PUBLIC SLANG_USE_THREADS)
endif()

if(SLANG_USE_MIMALLOC)
  target_link_libraries(slang_slang PRIVATE ${mimalloc_target})
endif()

# If building the Python library we'll end up with a shared lib no matter what,
# so make sure we always build with PIC.
if(SLANG_INCLUDE_PYLIB)
  set_target_properties(slang_slang PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

# Run clang-tidy if desired. This is a separate project-specific variable so
# that it can apply just to the project itself and not any dependencies.
if(SLANG_CLANG_TIDY)
  set_target_properties(slang_slang PROPERTIES CXX_CLANG_TIDY
                                               ${SLANG_CLANG_TIDY})
endif()

# Set the magic _STATIC_DEFINE definition to assist with building combo static
# and shared libs in the same build.
if(NOT BUILD_SHARED_LIBS)
  target_compile_definitions(slang_slang PUBLIC SLANG_STATIC_DEFINE)
endif()

# For the generated export header, suppress annoying warnings
set(suppress_export_warnings
    "
#if defined(_MSC_VER) && !defined(__ICL)
  #pragma warning(disable:4251)
  #pragma warning(disable:4275)
#elif defined(__GNUC__) && !defined(__clang__)
  #pragma GCC diagnostic ignored \"-Wattributes\"
#endif
")

include(GenerateExportHeader)
generate_export_header(
  slang_slang
  BASE_NAME
  slang
  EXPORT_FILE_NAME
  ${CMAKE_CURRENT_BINARY_DIR}/slang/slang_export.h
  CUSTOM_CONTENT_FROM_VARIABLE
  suppress_export_warnings)

# Installation rules for headers.
if(SLANG_INCLUDE_INSTALL)
  install(
    DIRECTORY ../include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    COMPONENT slang_Development)
  install(
    DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/slang/diagnostics
    COMPONENT slang_Development)
  install(
    FILES ${CMAKE_CURRENT_BINARY_DIR}/slang/syntax/AllSyntax.h
          ${CMAKE_CURRENT_BINARY_DIR}/slang/syntax/SyntaxKind.h
          ${CMAKE_CURRENT_BINARY_DIR}/slang/syntax/SyntaxFwd.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/slang/syntax/
    COMPONENT slang_Development)
  install(
    FILES ${CMAKE_CURRENT_BINARY_DIR}/slang/parsing/TokenKind.h
          ${CMAKE_CURRENT_BINARY_DIR}/slang/parsing/KnownSystemName.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/slang/parsing/
    COMPONENT slang_Development)
  install(
    FILES ${CMAKE_CURRENT_BINARY_DIR}/slang/slang_export.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/slang/
    COMPONENT slang_Development)
endif()
