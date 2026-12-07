cmake_minimum_required(VERSION 3.20)
project(SpectraProfiler LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE SpectraProfiler_HEADERS  CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/Public/*.h")
file(GLOB_RECURSE SpectraProfiler_SOURCE   CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/Private/*.cpp")
file(GLOB_RECURSE SpectraProfiler_INL      CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/Public/*.inl")
file(GLOB_RECURSE SpectraProfiler_INTERNAL_HEADERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/Internal/*.h")

add_library(SpectraProfiler SHARED
    ${SpectraProfiler_HEADERS}
    ${SpectraProfiler_SOURCE}
    ${SpectraProfiler_INL}
    ${SpectraProfiler_INTERNAL_HEADERS}
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES
    ${SpectraProfiler_HEADERS}
    ${SpectraProfiler_SOURCE}
    ${SpectraProfiler_INL}
    ${SpectraProfiler_INTERNAL_HEADERS}
)

# No SPECTRA_BUILDING_RUNTIME: that is PlatformRuntime's export switch, and defining it here would re-export its symbols.
target_compile_definitions(SpectraProfiler PRIVATE
    SPECTRA_PROFILER_SHARED
)

# AUTO follows _DEBUG (set by the debug CRT); ON/OFF pin it. Module-scoped, so it never collides with a host's DEBUG.
set(SPEC_PROF_ENABLE_DEBUG_CHECKS AUTO CACHE STRING "SpectraProfiler asserts: AUTO (follow _DEBUG), ON or OFF")
set_property(CACHE SPEC_PROF_ENABLE_DEBUG_CHECKS PROPERTY STRINGS AUTO ON OFF)
if (SPEC_PROF_ENABLE_DEBUG_CHECKS STREQUAL "ON")
    target_compile_definitions(SpectraProfiler PUBLIC SPEC_PROF_DEBUG_CHECKS=1)
elseif (SPEC_PROF_ENABLE_DEBUG_CHECKS STREQUAL "OFF")
    target_compile_definitions(SpectraProfiler PUBLIC SPEC_PROF_DEBUG_CHECKS=0)
endif()

target_include_directories(SpectraProfiler
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Public
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Internal
)

target_precompile_headers(SpectraProfiler PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/Public/SpectraProfiler.h)

target_compile_options(SpectraProfiler PRIVATE
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>>:/arch:AVX2 /W4 /permissive->
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<NOT:$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>>>:-mavx2 -Wall -Wextra -Wpedantic>
)
