# =============================================================================
# ParallelCommunicator — CMakeLists.txt
#
# Process-to-process exchange: controllers, communicators, sockets, and the
# optional MPI and DIY backends. Layout follows the Logging standalone
# package (include/, src/, Testing/, Scripts/setup.py).
# =============================================================================
cmake_minimum_required(VERSION 3.16)

set(PARALLEL_COMMUNICATOR_VERSION 1.0.0)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(
    ParallelCommunicator
    VERSION ${PARALLEL_COMMUNICATOR_VERSION}
    DESCRIPTION "Exchange values between separate processes"
    HOMEPAGE_URL "https://github.com/KhwarizmiAnalytix/ParallelCommunicator"
    LANGUAGES CXX C
  )
  set(PARALLEL_COMMUNICATOR_STANDALONE ON)
  include(CTest)
  enable_testing()
  option(BUILD_SHARED_LIBS "Build shared libraries" ON)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
  set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
else()
  set(PARALLEL_COMMUNICATOR_STANDALONE OFF)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/Cmake")
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

include(lto)
parallel_communicator_lto_compute_default(_lto_default PROFILE SUPPORT)
set(PARALLEL_COMMUNICATOR_LTO_MODE "${_lto_default}"
    CACHE STRING
          "LTO mode for ParallelCommunicator: off | thin | full | ipo | auto"
)
set_property(
  CACHE PARALLEL_COMMUNICATOR_LTO_MODE PROPERTY STRINGS off thin full ipo auto
)

option(PARALLEL_COMMUNICATOR_ENABLE_COVERAGE
       "Enable coverage instrumentation for ParallelCommunicator" OFF
)
option(PARALLEL_COMMUNICATOR_ENABLE_TESTING
       "Build ParallelCommunicator test suite" ON
)
option(PARALLEL_COMMUNICATOR_ENABLE_EXAMPLES
       "Build ParallelCommunicator example programs" OFF
)
option(PARALLEL_COMMUNICATOR_ENABLE_GTEST
       "Enable GoogleTest for ParallelCommunicator" ON
)
option(PARALLEL_COMMUNICATOR_ENABLE_BENCHMARK
       "Enable Google Benchmark for ParallelCommunicator" OFF
)
option(PARALLEL_COMMUNICATOR_ENABLE_MPI "Build the MPI backend" OFF)
option(PARALLEL_COMMUNICATOR_ENABLE_DIY
       "Build DIY assigner helpers (requires DIY2 headers)" OFF
)
option(PARALLEL_COMMUNICATOR_ENABLE_MPI4PY
       "Build the mpi4py communicator bridge" OFF
)

option(PARALLEL_COMMUNICATOR_ENABLE_ICECC
       "Use Icecream (icecc) distributed compiler for ParallelCommunicator" OFF
)
mark_as_advanced(PARALLEL_COMMUNICATOR_ENABLE_ICECC)
option(PARALLEL_COMMUNICATOR_ENABLE_CACHE
       "Enable compiler caching for ParallelCommunicator targets" ON
)
mark_as_advanced(PARALLEL_COMMUNICATOR_ENABLE_CACHE)
option(PARALLEL_COMMUNICATOR_ENABLE_CLANGTIDY
       "Enable clang-tidy static analysis for ParallelCommunicator" OFF
)
mark_as_advanced(PARALLEL_COMMUNICATOR_ENABLE_CLANGTIDY)
option(PARALLEL_COMMUNICATOR_ENABLE_FIX
       "Enable clang-tidy fix-errors and fix options for ParallelCommunicator"
       OFF
)
mark_as_advanced(PARALLEL_COMMUNICATOR_ENABLE_FIX)
option(PARALLEL_COMMUNICATOR_ENABLE_IWYU
       "Enable include-what-you-use analysis for ParallelCommunicator" OFF
)
mark_as_advanced(PARALLEL_COMMUNICATOR_ENABLE_IWYU)
option(PARALLEL_COMMUNICATOR_ENABLE_SANITIZER
       "Build ParallelCommunicator with sanitizer support (Clang/GCC only)" OFF
)
set(PARALLEL_COMMUNICATOR_SANITIZER_TYPE "address"
    CACHE STRING
          "Sanitizer type. Options: address, undefined, thread, memory, leak"
)
set_property(
  CACHE PARALLEL_COMMUNICATOR_SANITIZER_TYPE PROPERTY STRINGS address undefined
                                                      thread memory leak
)
mark_as_advanced(PARALLEL_COMMUNICATOR_ENABLE_SANITIZER
                 PARALLEL_COMMUNICATOR_SANITIZER_TYPE
)
option(PARALLEL_COMMUNICATOR_ENABLE_SPELL
       "Enable check-only spell checking for ParallelCommunicator" OFF
)
mark_as_advanced(PARALLEL_COMMUNICATOR_ENABLE_SPELL)
option(PARALLEL_COMMUNICATOR_ENABLE_VALGRIND
       "Execute ParallelCommunicator test suite with Valgrind" OFF
)
mark_as_advanced(PARALLEL_COMMUNICATOR_ENABLE_VALGRIND)
set(PARALLEL_COMMUNICATOR_LINKER_CHOICE "default"
    CACHE STRING "Linker: default, lld, mold, gold, lld-link"
)
set_property(
  CACHE PARALLEL_COMMUNICATOR_LINKER_CHOICE PROPERTY STRINGS default lld mold
                                                     gold lld-link
)
mark_as_advanced(PARALLEL_COMMUNICATOR_LINKER_CHOICE)
set(PARALLEL_COMMUNICATOR_CACHE_BACKEND "none"
    CACHE STRING "Compiler cache backend. Options: none, ccache, sccache, buildcache"
)
set_property(
  CACHE PARALLEL_COMMUNICATOR_CACHE_BACKEND PROPERTY STRINGS none ccache sccache
                                                     buildcache
)
mark_as_advanced(PARALLEL_COMMUNICATOR_CACHE_BACKEND)
set(PARALLEL_COMMUNICATOR_CXX_STANDARD "20"
    CACHE STRING "C++ standard. Options: 17 20 23"
)
set_property(CACHE PARALLEL_COMMUNICATOR_CXX_STANDARD PROPERTY STRINGS 17 20 23)
if(NOT PARALLEL_COMMUNICATOR_CXX_STANDARD MATCHES "^(17|20|23)$")
  message(FATAL_ERROR "PARALLEL_COMMUNICATOR_CXX_STANDARD must be 17, 20, or 23")
endif()

include(checks)
include(build_type)
include(platform)
include(cache)
include(helper_macros)
if(PARALLEL_COMMUNICATOR_ENABLE_SANITIZER)
  include(sanitize)
  parallel_communicator_configure_sanitizer(PARALLEL_COMMUNICATOR)
endif()
if(PARALLEL_COMMUNICATOR_ENABLE_SPELL)
  include(spell)
endif()
if(PARALLEL_COMMUNICATOR_ENABLE_VALGRIND)
  include(valgrind)
endif()
if(PARALLEL_COMMUNICATOR_ENABLE_COVERAGE)
  include(coverage)
elseif(MSVC)
  string(APPEND CMAKE_EXE_LINKER_FLAGS " /DEBUG:FULL")
  string(APPEND CMAKE_SHARED_LINKER_FLAGS " /DEBUG:FULL")
endif()

set(CMAKE_CXX_STANDARD ${PARALLEL_COMMUNICATOR_CXX_STANDARD})
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(ParallelCommunicatorOptions)
include("${CMAKE_CURRENT_SOURCE_DIR}/Cmake/socket_features.cmake")
include(hash_source)

find_package(Threads REQUIRED)

set(_pc_common_includes
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/common>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/core>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/system>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/common>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/core>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/system>
)

function(parallel_communicator_add_module module_name)
  cmake_parse_arguments(ARG "" "" "SOURCES;DEPS;INCLUDES" ${ARGN})
  add_library(${module_name} ${ARG_SOURCES})
  add_library(ParallelCommunicator::${module_name} ALIAS ${module_name})
  target_include_directories(
    ${module_name} PUBLIC ${_pc_common_includes} ${ARG_INCLUDES}
  )
  if(ARG_DEPS)
    target_link_libraries(${module_name} PUBLIC ${ARG_DEPS})
  endif()
  parallel_communicator_export_definitions(${module_name})
  parallel_communicator_apply_target(${module_name})
  install(
    TARGETS ${module_name}
    EXPORT ParallelCommunicatorTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  )
endfunction()

set(_system_sources
    src/common/base_object.cxx
    src/system/system_client_socket.cxx
    src/system/system_directory.cxx
    src/system/system_server_socket.cxx
    src/system/system_socket.cxx
    src/system/system_thread_messager.cxx
)
set(_system_defines)
if(HAVE_GETSOCKNAME_WITH_SOCKLEN_T)
  list(APPEND _system_defines "HAVE_GETSOCKNAME_WITH_SOCKLEN_T")
endif()
if(HAVE_SO_REUSEADDR)
  list(APPEND _system_defines "HAVE_SO_REUSEADDR")
endif()
set_source_files_properties(
  src/system/system_socket.cxx PROPERTIES COMPILE_DEFINITIONS "${_system_defines}"
)

parallel_communicator_add_module(
  ParallelSystem
  SOURCES
  ${_system_sources}
  DEPS
  Threads::Threads
)
if(WIN32)
  target_link_libraries(ParallelSystem PUBLIC ws2_32 wsock32)
endif()
if(HAVE_LIBSOCKET)
  target_link_libraries(ParallelSystem PUBLIC socket)
endif()

parallel_communicator_hash_source(
  INPUT "${CMAKE_CURRENT_SOURCE_DIR}/src/core/parallel_socket_communicator.cxx"
  NAME "parallel_socket_communicator_hash" HEADER_OUTPUT _socket_hash_header
)

set(_core_sources
    src/core/bounding_box.cxx
    src/core/parallel_communicator.cxx
    src/core/parallel_directory.cxx
    src/core/parallel_dummy_communicator.cxx
    src/core/parallel_dummy_controller.cxx
    src/core/parallel_multi_process_controller.cxx
    src/core/parallel_multi_process_stream.cxx
    src/core/parallel_process.cxx
    src/core/parallel_process_group.cxx
    src/core/parallel_socket_communicator.cxx
    src/core/parallel_socket_controller.cxx
    src/core/parallel_sub_communicator.cxx
    src/core/parallel_sub_group.cxx
    src/core/parallel_system_tools.cxx
    ${_socket_hash_header}
)
parallel_communicator_add_module(
  ParallelCore
  SOURCES
  ${_core_sources}
  DEPS
  ParallelCommunicator::ParallelSystem
)
target_include_directories(
  ParallelCore BEFORE PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
)

set(_installed_modules ParallelSystem ParallelCore)

if(PARALLEL_COMMUNICATOR_ENABLE_DIY)
  parallel_communicator_add_module(
    ParallelDIY
    SOURCES
    src/diy/diy_explicit_assigner.cxx
    src/diy/diy_utilities.cxx
    DEPS
    ParallelCommunicator::ParallelCore
    INCLUDES
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/diy>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/diy>
  )
  target_compile_definitions(ParallelDIY PUBLIC DIY_NO_THREADS)
  list(APPEND _installed_modules ParallelDIY)
endif()

if(PARALLEL_COMMUNICATOR_ENABLE_MPI)
  find_package(MPI REQUIRED)
  parallel_communicator_add_module(
    ParallelMPI
    SOURCES
    src/mpi/mpi_communicator.cxx
    src/mpi/mpi_controller.cxx
    src/mpi/mpi_event_log.cxx
    src/mpi/mpi_utilities.cxx
    DEPS
    ParallelCommunicator::ParallelCore
    MPI::MPI_CXX
    INCLUDES
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/mpi>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/mpi>
  )
  list(APPEND _installed_modules ParallelMPI)
endif()

if(PARALLEL_COMMUNICATOR_ENABLE_MPI4PY)
  if(NOT PARALLEL_COMMUNICATOR_ENABLE_MPI)
    message(FATAL_ERROR "PARALLEL_COMMUNICATOR_ENABLE_MPI4PY requires MPI")
  endif()
  find_package(Python3 REQUIRED COMPONENTS Development)
  parallel_communicator_add_module(
    ParallelMPI4Py
    SOURCES
    src/mpi4py/mpi4py_communicator.cxx
    DEPS
    ParallelCommunicator::ParallelMPI
    Python3::Python
    INCLUDES
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/mpi4py>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/mpi4py>
  )
  list(APPEND _installed_modules ParallelMPI4Py)
endif()

add_library(ParallelCommunicator INTERFACE)
add_library(ParallelCommunicator::ParallelCommunicator ALIAS ParallelCommunicator)
target_link_libraries(
  ParallelCommunicator INTERFACE ParallelCommunicator::ParallelSystem
                                 ParallelCommunicator::ParallelCore
)
if(TARGET ParallelCommunicator::ParallelDIY)
  target_link_libraries(
    ParallelCommunicator INTERFACE ParallelCommunicator::ParallelDIY
  )
endif()
if(TARGET ParallelCommunicator::ParallelMPI)
  target_link_libraries(
    ParallelCommunicator INTERFACE ParallelCommunicator::ParallelMPI
  )
endif()
if(TARGET ParallelCommunicator::ParallelMPI4Py)
  target_link_libraries(
    ParallelCommunicator INTERFACE ParallelCommunicator::ParallelMPI4Py
  )
endif()
install(
  TARGETS ParallelCommunicator
  EXPORT ParallelCommunicatorTargets
)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/ParallelCommunicator")

configure_package_config_file(
  Cmake/ParallelCommunicatorConfig.cmake.in
  "${CMAKE_CURRENT_BINARY_DIR}/ParallelCommunicatorConfig.cmake"
  INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ParallelCommunicator"
)
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/ParallelCommunicatorConfigVersion.cmake"
  VERSION ${PARALLEL_COMMUNICATOR_VERSION} COMPATIBILITY SameMajorVersion
)
install(
  EXPORT ParallelCommunicatorTargets
  FILE ParallelCommunicatorTargets.cmake
  NAMESPACE ParallelCommunicator::
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ParallelCommunicator"
)
install(
  FILES "${CMAKE_CURRENT_BINARY_DIR}/ParallelCommunicatorConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/ParallelCommunicatorConfigVersion.cmake"
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ParallelCommunicator"
)

if(PARALLEL_COMMUNICATOR_ENABLE_TESTING)
  add_subdirectory(Testing/Cxx)
endif()

if(PARALLEL_COMMUNICATOR_ENABLE_EXAMPLES)
  add_executable(monte_carlo examples/monte_carlo.cxx)
  if(PARALLEL_COMMUNICATOR_ENABLE_MPI)
    target_compile_definitions(monte_carlo PRIVATE MONTE_CARLO_USE_MPI)
    target_link_libraries(monte_carlo PRIVATE ParallelCommunicator::ParallelMPI)
  else()
    target_link_libraries(monte_carlo PRIVATE ParallelCommunicator::ParallelCore)
  endif()
  if(PARALLEL_COMMUNICATOR_ENABLE_TESTING)
    add_test(NAME monte_carlo COMMAND monte_carlo)
    set_tests_properties(
      monte_carlo PROPERTIES TIMEOUT 60 LABELS "ParallelCommunicator"
    )
  endif()
endif()

message(STATUS "ParallelCommunicator configuration")
message("  C++ standard        : ${PARALLEL_COMMUNICATOR_CXX_STANDARD}")
message("  Shared libraries    : ${BUILD_SHARED_LIBS}")
message("  Testing             : ${PARALLEL_COMMUNICATOR_ENABLE_TESTING}")
message("  Examples            : ${PARALLEL_COMMUNICATOR_ENABLE_EXAMPLES}")
message("  MPI                 : ${PARALLEL_COMMUNICATOR_ENABLE_MPI}")
message("  DIY                 : ${PARALLEL_COMMUNICATOR_ENABLE_DIY}")
message("  MPI4Py              : ${PARALLEL_COMMUNICATOR_ENABLE_MPI4PY}")
message("  Sanitizers          : ${PARALLEL_COMMUNICATOR_ENABLE_SANITIZER}")
message("  Coverage            : ${PARALLEL_COMMUNICATOR_ENABLE_COVERAGE}")
message("  Clang-tidy          : ${PARALLEL_COMMUNICATOR_ENABLE_CLANGTIDY}")
message("  IWYU                : ${PARALLEL_COMMUNICATOR_ENABLE_IWYU}")
message(
  "  Cache               : ${PARALLEL_COMMUNICATOR_ENABLE_CACHE} (${PARALLEL_COMMUNICATOR_CACHE_BACKEND})"
)
message("  Icecc               : ${PARALLEL_COMMUNICATOR_ENABLE_ICECC}")
message("  LTO mode            : ${PARALLEL_COMMUNICATOR_LTO_MODE}")
