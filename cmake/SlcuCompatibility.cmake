# ~~~
# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
# ~~~

function(slang_manifest_json_string result value)
  string(REPLACE "\\" "\\\\" value "${value}")
  string(REPLACE "\"" "\\\"" value "${value}")
  string(REPLACE "\n" "\\n" value "${value}")
  string(REPLACE "\r" "\\r" value "${value}")
  string(REPLACE "\t" "\\t" value "${value}")
  set(${result} "\"${value}\"" PARENT_SCOPE)
endfunction()

# Check content on every build, including newly added source files and changes
# whose timestamps were preserved. Changed-only outputs avoid recompiling clients
# when the manifest is unchanged. The manifest target must precede compilation.
function(slang_add_compatibility_manifest target)
  cmake_parse_arguments(PARSE_ARGV 1 manifest "" "ROOT;OUTPUT"
                        "FEATURES;DEPENDENCIES")
  if(NOT manifest_ROOT OR NOT manifest_OUTPUT OR manifest_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "Invalid SLCU compatibility manifest configuration")
  endif()
  set(configurations ${CMAKE_CONFIGURATION_TYPES})
  if(NOT configurations)
    # Keep one empty entry for generators with no selected build type.
    set(configurations "${CMAKE_BUILD_TYPE};")
  endif()
  foreach(configuration IN LISTS configurations)
    string(TOUPPER "${configuration}" upper_configuration)
    separate_arguments(options NATIVE_COMMAND
      "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_${upper_configuration}}")
    set(options_json "[]")
    set(index 0)
    foreach(option IN LISTS options)
      slang_manifest_json_string(value "${option}")
      string(JSON options_json SET "${options_json}" ${index} "${value}")
      math(EXPR index "${index} + 1")
    endforeach()
    slang_manifest_json_string(source_root "${manifest_ROOT}")
    slang_manifest_json_string(build_root "${PROJECT_BINARY_DIR}")
    set(options_dir "${manifest_OUTPUT}/slcu/${configuration}")
    file(MAKE_DIRECTORY "${options_dir}")
    file(WRITE "${options_dir}/SlcuCompileOptions.json"
      "{\"options\":${options_json},\"roots\":{\"source\":${source_root},\"build\":${build_root}}}\n")
  endforeach()
  set(output "${manifest_OUTPUT}/slcu/$<CONFIG>")
  set(arguments --root "${manifest_ROOT}" --out "${output}"
                --compiler-options-file "${output}/SlcuCompileOptions.json")
  foreach(feature IN LISTS manifest_FEATURES)
    list(APPEND arguments --feature "${feature}")
  endforeach()
  foreach(dependency IN LISTS manifest_DEPENDENCIES)
    list(APPEND arguments --dependency "${dependency}")
  endforeach()
  set(header "${output}/SlcuCompilerFingerprint.h")
  add_custom_target(
    ${target}_slcu_manifest
    COMMAND ${Python_EXECUTABLE}
            "${manifest_ROOT}/scripts/slcu_manifest_gen.py" ${arguments}
    BYPRODUCTS "${header}"
               "${output}/SlcuCompilerProvenance.h"
               "${output}/SlcuCompatibilityManifest.json"
               "${output}/SlcuBuildProvenance.json"
    COMMENT "Checking SLCU compiler compatibility manifest"
    VERBATIM)
  add_dependencies(${target} ${target}_slcu_manifest)
  target_sources(${target} PRIVATE "${header}"
                 "${output}/SlcuCompilerProvenance.h")
  target_include_directories(${target} BEFORE PRIVATE "${output}")
endfunction()

# Resolve a selected dependency's header subtree from its actual usage requirements.
# Stable labels, rather than package installation paths, enter the manifest.
function(slang_manifest_header_dependency result target subtree)
  get_target_property(directories ${target} INTERFACE_INCLUDE_DIRECTORIES)
  foreach(directory IN LISTS directories)
    if(directory MATCHES "^\\$<INSTALL_INTERFACE:")
      continue()
    elseif(directory MATCHES "^\\$<BUILD_INTERFACE:(.*)>$")
      set(directory "${CMAKE_MATCH_1}")
    elseif(directory MATCHES "\\$<")
      message(FATAL_ERROR "Unsupported SLCU dependency include expression: ${directory}")
    endif()
    if(IS_DIRECTORY "${directory}/${subtree}")
      set(${result} "${directory}/${subtree}" PARENT_SCOPE)
      return()
    endif()
  endforeach()
  message(FATAL_ERROR "Cannot locate SLCU dependency headers for ${target}/${subtree}")
endfunction()
