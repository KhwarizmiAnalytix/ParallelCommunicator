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
option(PARALLEL_COMMUNICATOR_ENABLE_GLOO
       "Build the Gloo TCP backend (fetches Gloo when it is not installed)" OFF
)
option(PARALLEL_COMMUNICATOR_ENABLE_NCCL
       "Build the NCCL backend (requires CUDA and NCCL 2.18+)" OFF
)
option(PARALLEL_COMMUNICATOR_ENABLE_RCCL
       "Build the RCCL backend (requires HIP and RCCL with ncclCommSplit)" OFF
)
option(PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS
       "Build sibling-library adapter headers and their tests" OFF
)
set(PARALLEL_COMMUNICATOR_SERIALIZATION_ROOT ""
    CACHE PATH "Serialization repository root (send_object adapter)"
)
set(PARALLEL_COMMUNICATOR_LOGGING_ROOT ""
    CACHE PATH "Logging repository root (required by Memory's public headers)"
)
set(PARALLEL_COMMUNICATOR_LOGGING_LIBRARY ""
    CACHE FILEPATH "Built Logging shared library (for the Memory adapter)"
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

# ParallelCore still holds the VTK-era controller stack used by the MPI
# facade. Socket-pair, directory helpers, and the in-process task queue
# were removed; they are not part of the typed distribution API.
set(_core_sources
    src/core/bounding_box.cxx
    src/core/parallel_communicator.cxx
    src/core/parallel_dummy_communicator.cxx
    src/core/parallel_dummy_controller.cxx
    src/core/parallel_multi_process_controller.cxx
    src/core/parallel_multi_process_stream.cxx
    src/core/parallel_process.cxx
    src/core/parallel_process_group.cxx
    src/core/parallel_sub_communicator.cxx
    src/core/parallel_sub_group.cxx
)
parallel_communicator_add_module(
  ParallelCore
  SOURCES
  ${_core_sources}
  DEPS
  ParallelCommunicator::ParallelSystem
)

# Typed communication API (facade) next to the legacy controllers. The core
# of the facade is backend-independent and carries no legacy dependency;
# the MPI adapter below bridges to the legacy MPI communicator.
parallel_communicator_add_module(
  ParallelApi
  SOURCES
  src/parallel_communicator/local_communicator.cxx
  src/parallel_communicator/local_store.cxx
  src/parallel_communicator/request.cxx
  src/parallel_communicator/status.cxx
  src/parallel_communicator/tcp_store.cxx
  src/parallel_communicator/traced_communicator.cxx
  src/parallel_communicator/types.cxx
  DEPS
  ParallelCommunicator::ParallelSystem
  Threads::Threads
  INCLUDES
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/parallel_communicator>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/parallel_communicator>
)

set(_installed_modules ParallelSystem ParallelCore ParallelApi)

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
  # mpi_event_log needs the MPE profiling headers, which ship with MPICH
  # but not with Open MPI. Compile it only when mpe.h is available.
  find_path(
    PARALLEL_COMMUNICATOR_MPE_INCLUDE_DIR mpe.h
    HINTS ${MPI_CXX_INCLUDE_DIRS} ${MPI_CXX_INCLUDE_PATH}
  )
  set(_mpi_sources
      src/mpi/mpi_communicator.cxx
      src/mpi/mpi_controller.cxx
      src/mpi/mpi_utilities.cxx
  )
  if(PARALLEL_COMMUNICATOR_MPE_INCLUDE_DIR)
    list(APPEND _mpi_sources src/mpi/mpi_event_log.cxx)
  else()
    message(STATUS "mpe.h not found; mpi_event_log is not compiled")
  endif()
  parallel_communicator_add_module(
    ParallelMPI
    SOURCES
    ${_mpi_sources}
    DEPS
    ParallelCommunicator::ParallelCore
    MPI::MPI_CXX
    INCLUDES
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/mpi>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/mpi>
  )
  if(PARALLEL_COMMUNICATOR_MPE_INCLUDE_DIR)
    target_include_directories(
      ParallelMPI PRIVATE ${PARALLEL_COMMUNICATOR_MPE_INCLUDE_DIR}
    )
  endif()
  list(APPEND _installed_modules ParallelMPI)

  parallel_communicator_add_module(
    ParallelApiMPI
    SOURCES
    src/parallel_communicator/mpi/mpi_facade_communicator.cxx
    src/parallel_communicator/mpi/mpi_runtime.cxx
    DEPS
    ParallelCommunicator::ParallelApi
    ParallelCommunicator::ParallelMPI
  )
  list(APPEND _installed_modules ParallelApiMPI)
endif()

# Gloo is fetched and built as a private dependency. Its own options use
# short cache names (USE_CUDA, BUILD_TEST); set them before FetchContent so
# the embedded build stays CPU/TCP-only and does not clobber a later NCCL
# build of this project. Gloo's CMake requires 3.21.
if(PARALLEL_COMMUNICATOR_ENABLE_GLOO)
  if(CMAKE_VERSION VERSION_LESS 3.21)
    message(FATAL_ERROR "PARALLEL_COMMUNICATOR_ENABLE_GLOO requires CMake 3.21 or newer")
  endif()
  include(FetchContent)
  # Gloo's TCP transport is epoll-only. The libuv transport is the one that
  # runs on macOS. Build libuv in-tree so Gloo finds the uv_a target.
  set(LIBUV_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(LIBUV_BUILD_BENCH OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    libuv
    GIT_REPOSITORY https://github.com/libuv/libuv.git
    GIT_TAG v1.49.2
  )
  FetchContent_MakeAvailable(libuv)
  if(TARGET uv_a)
    get_target_property(_libuv_includes uv_a INTERFACE_INCLUDE_DIRECTORIES)
    if(_libuv_includes STREQUAL "_libuv_includes-NOTFOUND")
      set_target_properties(
        uv_a PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${libuv_SOURCE_DIR}/include"
      )
    endif()
  endif()
  set(BUILD_TEST OFF CACHE BOOL "" FORCE)
  set(BUILD_BENCHMARK OFF CACHE BOOL "" FORCE)
  set(USE_REDIS OFF CACHE BOOL "" FORCE)
  set(USE_IBVERBS OFF CACHE BOOL "" FORCE)
  set(USE_NCCL OFF CACHE BOOL "" FORCE)
  set(USE_RCCL OFF CACHE BOOL "" FORCE)
  set(USE_LIBUV ON CACHE BOOL "" FORCE)
  set(USE_CUDA OFF CACHE BOOL "" FORCE)
  set(USE_ROCM OFF CACHE BOOL "" FORCE)
  set(USE_MPI OFF CACHE BOOL "" FORCE)
  set(GLOO_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    gloo
    GIT_REPOSITORY https://github.com/facebookincubator/gloo.git
    GIT_TAG 7cca26113b63f6aa14b6ce054b77af44f9152212
  )
  FetchContent_MakeAvailable(gloo)
  parallel_communicator_add_module(
    ParallelApiGloo
    SOURCES
    src/parallel_communicator/gloo/gloo_runtime.cxx
    DEPS
    ParallelCommunicator::ParallelApi
  )
  target_link_libraries(ParallelApiGloo PRIVATE gloo)
  # The installed export must name every in-tree target ParallelApiGloo links.
  install(
    TARGETS gloo
    EXPORT ParallelCommunicatorTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  )
  target_include_directories(
    ParallelApiGloo PRIVATE ${gloo_SOURCE_DIR} ${gloo_BINARY_DIR} ${gloo_BINARY_DIR}/gloo
  )
  list(APPEND _installed_modules ParallelApiGloo)
endif()

if(PARALLEL_COMMUNICATOR_ENABLE_NCCL)
  enable_language(CUDA)
  find_package(CUDAToolkit REQUIRED)
  find_path(PARALLEL_COMMUNICATOR_NCCL_INCLUDE_DIR nccl.h)
  find_library(PARALLEL_COMMUNICATOR_NCCL_LIBRARY nccl)
  if(NOT PARALLEL_COMMUNICATOR_NCCL_INCLUDE_DIR OR NOT PARALLEL_COMMUNICATOR_NCCL_LIBRARY)
    message(FATAL_ERROR "NCCL headers and library were not found")
  endif()
  parallel_communicator_add_module(
    ParallelApiNCCL
    SOURCES
    src/parallel_communicator/nccl/nccl_runtime.cu
    DEPS
    ParallelCommunicator::ParallelApi
    CUDA::cudart
  )
  target_include_directories(
    ParallelApiNCCL PRIVATE ${PARALLEL_COMMUNICATOR_NCCL_INCLUDE_DIR}
                            ${CMAKE_CURRENT_SOURCE_DIR}/src/parallel_communicator
  )
  target_link_libraries(ParallelApiNCCL PRIVATE ${PARALLEL_COMMUNICATOR_NCCL_LIBRARY})
  set_target_properties(
    ParallelApiNCCL PROPERTIES CUDA_STANDARD "${PARALLEL_COMMUNICATOR_CXX_STANDARD}"
                               CUDA_STANDARD_REQUIRED ON
  )
  list(APPEND _installed_modules ParallelApiNCCL)
endif()

if(PARALLEL_COMMUNICATOR_ENABLE_RCCL)
  enable_language(HIP)
  find_path(
    PARALLEL_COMMUNICATOR_RCCL_INCLUDE_DIR
    NAMES rccl/rccl.h rccl.h
    HINTS /opt/rocm/include
  )
  find_library(
    PARALLEL_COMMUNICATOR_RCCL_LIBRARY
    NAMES rccl
    HINTS /opt/rocm/lib
  )
  if(NOT PARALLEL_COMMUNICATOR_RCCL_INCLUDE_DIR OR NOT PARALLEL_COMMUNICATOR_RCCL_LIBRARY)
    message(FATAL_ERROR "RCCL headers and library were not found")
  endif()
  set_source_files_properties(
    src/parallel_communicator/rccl/rccl_runtime.hip PROPERTIES LANGUAGE HIP
  )
  parallel_communicator_add_module(
    ParallelApiRCCL
    SOURCES
    src/parallel_communicator/rccl/rccl_runtime.hip
    DEPS
    ParallelCommunicator::ParallelApi
  )
  target_include_directories(
    ParallelApiRCCL PRIVATE ${PARALLEL_COMMUNICATOR_RCCL_INCLUDE_DIR}
                            ${CMAKE_CURRENT_SOURCE_DIR}/src/parallel_communicator
  )
  target_link_libraries(ParallelApiRCCL PRIVATE ${PARALLEL_COMMUNICATOR_RCCL_LIBRARY})
  list(APPEND _installed_modules ParallelApiRCCL)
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
                                 ParallelCommunicator::ParallelApi
)
if(TARGET ParallelCommunicator::ParallelApiMPI)
  target_link_libraries(
    ParallelCommunicator INTERFACE ParallelCommunicator::ParallelApiMPI
  )
endif()
if(TARGET ParallelCommunicator::ParallelApiGloo)
  target_link_libraries(
    ParallelCommunicator INTERFACE ParallelCommunicator::ParallelApiGloo
  )
endif()
if(TARGET ParallelCommunicator::ParallelApiNCCL)
  target_link_libraries(
    ParallelCommunicator INTERFACE ParallelCommunicator::ParallelApiNCCL
  )
endif()
if(TARGET ParallelCommunicator::ParallelApiRCCL)
  target_link_libraries(
    ParallelCommunicator INTERFACE ParallelCommunicator::ParallelApiRCCL
  )
endif()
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
  add_subdirectory(Benchmarks)
endif()

message(STATUS "ParallelCommunicator configuration")
message("  C++ standard        : ${PARALLEL_COMMUNICATOR_CXX_STANDARD}")
message("  Shared libraries    : ${BUILD_SHARED_LIBS}")
message("  Testing             : ${PARALLEL_COMMUNICATOR_ENABLE_TESTING}")
message("  Examples            : ${PARALLEL_COMMUNICATOR_ENABLE_EXAMPLES}")
message("  MPI                 : ${PARALLEL_COMMUNICATOR_ENABLE_MPI}")
message("  API facade          : ON")
message("  DIY                 : ${PARALLEL_COMMUNICATOR_ENABLE_DIY}")
message("  MPI4Py              : ${PARALLEL_COMMUNICATOR_ENABLE_MPI4PY}")
message("  Gloo                : ${PARALLEL_COMMUNICATOR_ENABLE_GLOO}")
message("  NCCL                : ${PARALLEL_COMMUNICATOR_ENABLE_NCCL}")
message("  RCCL                : ${PARALLEL_COMMUNICATOR_ENABLE_RCCL}")
message("  Adapters            : ${PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS}")
message("  Sanitizers          : ${PARALLEL_COMMUNICATOR_ENABLE_SANITIZER}")
message("  Coverage            : ${PARALLEL_COMMUNICATOR_ENABLE_COVERAGE}")
message("  Clang-tidy          : ${PARALLEL_COMMUNICATOR_ENABLE_CLANGTIDY}")
message("  IWYU                : ${PARALLEL_COMMUNICATOR_ENABLE_IWYU}")
message(
  "  Cache               : ${PARALLEL_COMMUNICATOR_ENABLE_CACHE} (${PARALLEL_COMMUNICATOR_CACHE_BACKEND})"
)
message("  Icecc               : ${PARALLEL_COMMUNICATOR_ENABLE_ICECC}")
message("  LTO mode            : ${PARALLEL_COMMUNICATOR_LTO_MODE}")
