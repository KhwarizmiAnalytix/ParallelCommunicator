# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# =============================================================================
# ParallelCommunicator — CMakeLists.txt
#
# Process-to-process exchange: controllers, communicators, sockets, and the
# optional MPI backend. Layout follows the Logging standalone package (include/,
# src/, Testing/, Scripts/setup.py).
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
option(PARALLEL_COMMUNICATOR_ENABLE_MPI4PY
       "Build the mpi4py communicator bridge" OFF
)
option(PARALLEL_COMMUNICATOR_ENABLE_GLOO
       "Build the Gloo TCP backend (fetches Gloo when it is not installed)" OFF
)
option(PARALLEL_COMMUNICATOR_ENABLE_GRPC
       "Route legacy controller RMI through gRPC" OFF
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
mark_as_advanced(
  PARALLEL_COMMUNICATOR_ENABLE_SANITIZER PARALLEL_COMMUNICATOR_SANITIZER_TYPE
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
    CACHE STRING
          "Compiler cache backend. Options: none, ccache, sccache, buildcache"
)
set_property(
  CACHE PARALLEL_COMMUNICATOR_CACHE_BACKEND PROPERTY STRINGS none ccache
                                                     sccache buildcache
)
mark_as_advanced(PARALLEL_COMMUNICATOR_CACHE_BACKEND)
set(PARALLEL_COMMUNICATOR_CXX_STANDARD "20"
    CACHE STRING "C++ standard. Options: 20 23"
)
set_property(CACHE PARALLEL_COMMUNICATOR_CXX_STANDARD PROPERTY STRINGS 20 23)
if(NOT PARALLEL_COMMUNICATOR_CXX_STANDARD MATCHES "^(20|23)$")
  message(FATAL_ERROR "PARALLEL_COMMUNICATOR_CXX_STANDARD must be 20 or 23")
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
    src/system/system_client_socket.cxx src/system/system_directory.cxx
    src/system/system_server_socket.cxx src/system/system_socket.cxx
)
set(_system_defines)
if(HAVE_GETSOCKNAME_WITH_SOCKLEN_T)
  list(APPEND _system_defines "HAVE_GETSOCKNAME_WITH_SOCKLEN_T")
endif()
if(HAVE_SO_REUSEADDR)
  list(APPEND _system_defines "HAVE_SO_REUSEADDR")
endif()
set_source_files_properties(
  src/system/system_socket.cxx PROPERTIES COMPILE_DEFINITIONS
                                          "${_system_defines}"
)

parallel_communicator_add_module(
  ParallelSystem SOURCES ${_system_sources} DEPS Threads::Threads
)
if(WIN32)
  target_link_libraries(ParallelSystem PUBLIC ws2_32 wsock32)
endif()
if(HAVE_LIBSOCKET)
  target_link_libraries(ParallelSystem PUBLIC socket)
endif()

# ParallelCore still holds the VTK-era controller stack used by the MPI facade.
# Socket-pair, directory helpers, and the in-process task queue were removed;
# they are not part of the typed distribution API.
set(_core_sources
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
  ParallelCore SOURCES ${_core_sources} DEPS
  ParallelCommunicator::ParallelSystem
)

# Legacy RMI is a gRPC call, not a second communicator. The stubs are generated
# from src/grpc/rmi.proto when this option is on.
if(PARALLEL_COMMUNICATOR_ENABLE_GRPC)
  find_package(Protobuf CONFIG REQUIRED)
  find_package(gRPC CONFIG REQUIRED)
  if(NOT TARGET protobuf::protoc OR NOT TARGET gRPC::grpc_cpp_plugin)
    message(
      FATAL_ERROR
        "PARALLEL_COMMUNICATOR_ENABLE_GRPC requires protobuf::protoc and "
        "gRPC::grpc_cpp_plugin from the Protobuf and gRPC CMake packages"
    )
  endif()
  get_target_property(_pc_protoc protobuf::protoc LOCATION)
  get_target_property(_pc_grpc_plugin gRPC::grpc_cpp_plugin LOCATION)
  if(NOT _pc_protoc OR NOT _pc_grpc_plugin)
    message(
      FATAL_ERROR
        "PARALLEL_COMMUNICATOR_ENABLE_GRPC could not locate protoc or \
grpc_cpp_plugin"
    )
  endif()
  set(_pc_grpc_gen "${CMAKE_CURRENT_BINARY_DIR}/grpc")
  file(MAKE_DIRECTORY "${_pc_grpc_gen}")
  set(_pc_rmi_pb
      "${_pc_grpc_gen}/rmi.pb.cc" "${_pc_grpc_gen}/rmi.pb.h"
      "${_pc_grpc_gen}/rmi.grpc.pb.cc" "${_pc_grpc_gen}/rmi.grpc.pb.h"
  )
  add_custom_command(
    OUTPUT ${_pc_rmi_pb}
    COMMAND
      "${_pc_protoc}" ARGS --proto_path=${CMAKE_CURRENT_SOURCE_DIR}/src/grpc
      --cpp_out=${_pc_grpc_gen} --grpc_out=${_pc_grpc_gen}
      --plugin=protoc-gen-grpc=${_pc_grpc_plugin}
      ${CMAKE_CURRENT_SOURCE_DIR}/src/grpc/rmi.proto
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/grpc/rmi.proto" "${_pc_protoc}"
            "${_pc_grpc_plugin}"
    COMMENT "Generating gRPC RMI stubs"
    VERBATIM
  )
  # Compile the stubs in their own objects. Linking gRPC onto ParallelCore
  # directly puts its include directories on every core translation unit, which
  # clashes with the platform headers.
  add_library(
    parallel_communicator_grpc_objects OBJECT src/grpc/grpc_rmi_transport.cxx
                                              ${_pc_rmi_pb}
  )
  set_target_properties(
    parallel_communicator_grpc_objects PROPERTIES POSITION_INDEPENDENT_CODE ON
  )
  target_include_directories(
    parallel_communicator_grpc_objects
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include/common"
            "${CMAKE_CURRENT_SOURCE_DIR}/include/core"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/grpc" "${_pc_grpc_gen}"
  )
  # Homebrew's gRPC package exports /opt/homebrew/include as a system include.
  # Placing that directory ahead of the compiler's libc++ headers makes size_t
  # disappear. Treat it as an implicit directory so CMake does not emit -isystem
  # for it, then search it after the standard library.
  set(_pc_grpc_idafter)
  foreach(_pc_grpc_dep gRPC::grpc++ protobuf::libprotobuf)
    get_target_property(
      _pc_dep_incs ${_pc_grpc_dep} INTERFACE_INCLUDE_DIRECTORIES
    )
    if(_pc_dep_incs)
      list(APPEND _pc_grpc_idafter ${_pc_dep_incs})
    endif()
  endforeach()
  if(_pc_grpc_idafter)
    list(REMOVE_DUPLICATES _pc_grpc_idafter)
  endif()
  foreach(_pc_dep_inc IN LISTS _pc_grpc_idafter)
    if(NOT _pc_dep_inc MATCHES "^\\$<")
      target_compile_options(
        parallel_communicator_grpc_objects
        PRIVATE "SHELL:-idirafter ${_pc_dep_inc}"
      )
    endif()
  endforeach()
  target_compile_definitions(
    parallel_communicator_grpc_objects PRIVATE PROTOBUF_USE_DLLS
  )
  # Link the imported libraries by path. target_link_libraries on the imported
  # targets also injects their include directories, and those -isystem entries
  # break libc++ on this toolchain.
  set(_pc_grpc_link_libs)
  set(_pc_grpc_link_queue gRPC::grpc++)
  set(_pc_grpc_link_seen)
  while(_pc_grpc_link_queue)
    list(POP_FRONT _pc_grpc_link_queue _pc_grpc_link_item)
    if(_pc_grpc_link_item STREQUAL "" OR _pc_grpc_link_item IN_LIST
                                         _pc_grpc_link_seen
    )
      continue()
    endif()
    if(_pc_grpc_link_item MATCHES "^\\$<LINK_ONLY:(.+)>$")
      set(_pc_grpc_link_item "${CMAKE_MATCH_1}")
    endif()
    if(_pc_grpc_link_item MATCHES "^\\$<")
      continue()
    endif()
    list(APPEND _pc_grpc_link_seen "${_pc_grpc_link_item}")
    if(TARGET "${_pc_grpc_link_item}")
      get_target_property(
        _pc_grpc_link_deps "${_pc_grpc_link_item}" INTERFACE_LINK_LIBRARIES
      )
      if(_pc_grpc_link_deps)
        list(APPEND _pc_grpc_link_queue ${_pc_grpc_link_deps})
      endif()
      if(_pc_grpc_link_item STREQUAL "Threads::Threads")
        list(APPEND _pc_grpc_link_libs Threads::Threads)
      else()
        set(_pc_grpc_link_loc "")
        get_target_property(
          _pc_grpc_link_rel "${_pc_grpc_link_item}" IMPORTED_LOCATION_RELEASE
        )
        if(_pc_grpc_link_rel)
          set(_pc_grpc_link_loc "${_pc_grpc_link_rel}")
        else()
          get_target_property(
            _pc_grpc_link_any "${_pc_grpc_link_item}" IMPORTED_LOCATION
          )
          if(_pc_grpc_link_any)
            set(_pc_grpc_link_loc "${_pc_grpc_link_any}")
          endif()
        endif()
        if(_pc_grpc_link_loc)
          list(APPEND _pc_grpc_link_libs "${_pc_grpc_link_loc}")
        endif()
      endif()
    else()
      list(APPEND _pc_grpc_link_libs "${_pc_grpc_link_item}")
    endif()
  endwhile()
  # A Debug build of a Release-only gRPC package has no imported location. The
  # shared libraries are still the ones the package installed.
  set(_pc_grpc_joined "${_pc_grpc_link_libs}")
  if(NOT _pc_grpc_joined MATCHES "grpc\\+\\+")
    foreach(_pc_grpc_name grpc++ grpc gpr)
      unset(_pc_grpc_found CACHE)
      find_library(_pc_grpc_found NAMES "${_pc_grpc_name}")
      if(_pc_grpc_found)
        list(APPEND _pc_grpc_link_libs "${_pc_grpc_found}")
      endif()
    endforeach()
  endif()
  if(_pc_grpc_link_libs)
    list(REMOVE_DUPLICATES _pc_grpc_link_libs)
    target_link_libraries(ParallelCore PRIVATE ${_pc_grpc_link_libs})
  endif()
  target_sources(
    ParallelCore PRIVATE $<TARGET_OBJECTS:parallel_communicator_grpc_objects>
  )
  add_dependencies(ParallelCore parallel_communicator_grpc_objects)
  target_include_directories(
    ParallelCore PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/grpc"
  )
  target_compile_definitions(
    ParallelCore PUBLIC PARALLEL_COMMUNICATOR_ENABLE_GRPC=1
  )
endif()

# Typed communication API (facade) next to the legacy controllers. The core of
# the facade is backend-independent and carries no legacy dependency; the MPI
# adapter below bridges to the legacy MPI communicator.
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

if(PARALLEL_COMMUNICATOR_ENABLE_MPI)
  find_package(MPI REQUIRED)
  # FindMPI also searches the default prefix and can report a directory such as
  # /opt/homebrew/include. As a system include, that directory is searched
  # before the compiler's C++ headers. The wrapper's own include directory is
  # the one mpicxx uses.
  if(TARGET MPI::MPI_CXX AND MPI_CXX_COMPILER_INCLUDE_DIRS)
    set_target_properties(
      MPI::MPI_CXX
      PROPERTIES INTERFACE_INCLUDE_DIRECTORIES
                 "${MPI_CXX_COMPILER_INCLUDE_DIRS}"
                 INTERFACE_SYSTEM_INCLUDE_DIRECTORIES
                 "${MPI_CXX_COMPILER_INCLUDE_DIRS}"
    )
  endif()
  if(TARGET MPI::MPI_C AND MPI_C_COMPILER_INCLUDE_DIRS)
    set_target_properties(
      MPI::MPI_C
      PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${MPI_C_COMPILER_INCLUDE_DIRS}"
                 INTERFACE_SYSTEM_INCLUDE_DIRECTORIES
                 "${MPI_C_COMPILER_INCLUDE_DIRS}"
    )
  endif()
  # mpi_event_log needs the MPE profiling headers, which ship with MPICH but not
  # with Open MPI. Compile it only when mpe.h is available.
  find_path(PARALLEL_COMMUNICATOR_MPE_INCLUDE_DIR mpe.h
            HINTS ${MPI_CXX_INCLUDE_DIRS} ${MPI_CXX_INCLUDE_PATH}
  )
  set(_mpi_sources src/mpi/mpi_communicator.cxx src/mpi/mpi_controller.cxx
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

# Gloo is fetched and built as a private dependency. Its own options use short
# cache names (USE_CUDA, BUILD_TEST); set them before FetchContent so the
# embedded build stays CPU/TCP-only and does not clobber a later NCCL build of
# this project. Gloo's CMake requires 3.21.
if(PARALLEL_COMMUNICATOR_ENABLE_GLOO)
  if(CMAKE_VERSION VERSION_LESS 3.21)
    message(
      FATAL_ERROR
        "PARALLEL_COMMUNICATOR_ENABLE_GLOO requires CMake 3.21 or newer"
    )
  endif()
  include(FetchContent)
  # Gloo's TCP transport is epoll-only. The libuv transport is the one that runs
  # on macOS. Build libuv in-tree so Gloo finds the uv_a target.
  set(LIBUV_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(LIBUV_BUILD_BENCH OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    libuv GIT_REPOSITORY https://github.com/libuv/libuv.git GIT_TAG v1.49.2
  )
  FetchContent_MakeAvailable(libuv)
  if(TARGET uv_a)
    get_target_property(_libuv_includes uv_a INTERFACE_INCLUDE_DIRECTORIES)
    if(_libuv_includes STREQUAL "_libuv_includes-NOTFOUND")
      set_target_properties(
        uv_a PROPERTIES INTERFACE_INCLUDE_DIRECTORIES
                        "${libuv_SOURCE_DIR}/include"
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
    gloo GIT_REPOSITORY https://github.com/facebookincubator/gloo.git
    GIT_TAG 7cca26113b63f6aa14b6ce054b77af44f9152212
  )
  FetchContent_MakeAvailable(gloo)
  parallel_communicator_add_module(
    ParallelApiGloo SOURCES src/parallel_communicator/gloo/gloo_runtime.cxx
    DEPS ParallelCommunicator::ParallelApi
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
    ParallelApiGloo PRIVATE ${gloo_SOURCE_DIR} ${gloo_BINARY_DIR}
                            ${gloo_BINARY_DIR}/gloo
  )
  list(APPEND _installed_modules ParallelApiGloo)
endif()

if(PARALLEL_COMMUNICATOR_ENABLE_NCCL)
  enable_language(CUDA)
  find_package(CUDAToolkit REQUIRED)
  find_path(PARALLEL_COMMUNICATOR_NCCL_INCLUDE_DIR nccl.h)
  find_library(PARALLEL_COMMUNICATOR_NCCL_LIBRARY nccl)
  if(NOT PARALLEL_COMMUNICATOR_NCCL_INCLUDE_DIR
     OR NOT PARALLEL_COMMUNICATOR_NCCL_LIBRARY
  )
    message(FATAL_ERROR "NCCL headers and library were not found")
  endif()
  parallel_communicator_add_module(
    ParallelApiNCCL SOURCES src/parallel_communicator/nccl/nccl_runtime.cu DEPS
    ParallelCommunicator::ParallelApi CUDA::cudart
  )
  target_include_directories(
    ParallelApiNCCL
    PRIVATE ${PARALLEL_COMMUNICATOR_NCCL_INCLUDE_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}/src/parallel_communicator
  )
  target_link_libraries(
    ParallelApiNCCL PRIVATE ${PARALLEL_COMMUNICATOR_NCCL_LIBRARY}
  )
  set_target_properties(
    ParallelApiNCCL
    PROPERTIES CUDA_STANDARD "${PARALLEL_COMMUNICATOR_CXX_STANDARD}"
               CUDA_STANDARD_REQUIRED ON
  )
  list(APPEND _installed_modules ParallelApiNCCL)
endif()

if(PARALLEL_COMMUNICATOR_ENABLE_RCCL)
  enable_language(HIP)
  find_path(PARALLEL_COMMUNICATOR_RCCL_INCLUDE_DIR NAMES rccl/rccl.h rccl.h
            HINTS /opt/rocm/include
  )
  find_library(
    PARALLEL_COMMUNICATOR_RCCL_LIBRARY NAMES rccl HINTS /opt/rocm/lib
  )
  if(NOT PARALLEL_COMMUNICATOR_RCCL_INCLUDE_DIR
     OR NOT PARALLEL_COMMUNICATOR_RCCL_LIBRARY
  )
    message(FATAL_ERROR "RCCL headers and library were not found")
  endif()
  set_source_files_properties(
    src/parallel_communicator/rccl/rccl_runtime.hip PROPERTIES LANGUAGE HIP
  )
  parallel_communicator_add_module(
    ParallelApiRCCL SOURCES src/parallel_communicator/rccl/rccl_runtime.hip
    DEPS ParallelCommunicator::ParallelApi
  )
  target_include_directories(
    ParallelApiRCCL
    PRIVATE ${PARALLEL_COMMUNICATOR_RCCL_INCLUDE_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}/src/parallel_communicator
  )
  target_link_libraries(
    ParallelApiRCCL PRIVATE ${PARALLEL_COMMUNICATOR_RCCL_LIBRARY}
  )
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
add_library(
  ParallelCommunicator::ParallelCommunicator ALIAS ParallelCommunicator
)
target_compile_features(
  ParallelCommunicator INTERFACE cxx_std_${PARALLEL_COMMUNICATOR_CXX_STANDARD}
)
target_link_libraries(
  ParallelCommunicator
  INTERFACE ParallelCommunicator::ParallelSystem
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
install(TARGETS ParallelCommunicator EXPORT ParallelCommunicatorTargets)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES LICENSE
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/ParallelCommunicator"
)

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
  add_subdirectory(Examples)
endif()

message(STATUS "ParallelCommunicator configuration")
message("  C++ standard        : ${PARALLEL_COMMUNICATOR_CXX_STANDARD}")
message("  Shared libraries    : ${BUILD_SHARED_LIBS}")
message("  Testing             : ${PARALLEL_COMMUNICATOR_ENABLE_TESTING}")
message("  Examples            : ${PARALLEL_COMMUNICATOR_ENABLE_EXAMPLES}")
message("  MPI                 : ${PARALLEL_COMMUNICATOR_ENABLE_MPI}")
message("  API facade          : ON")
message("  MPI4Py              : ${PARALLEL_COMMUNICATOR_ENABLE_MPI4PY}")
message("  Gloo                : ${PARALLEL_COMMUNICATOR_ENABLE_GLOO}")
message("  gRPC                : ${PARALLEL_COMMUNICATOR_ENABLE_GRPC}")
message("  NCCL                : ${PARALLEL_COMMUNICATOR_ENABLE_NCCL}")
message("  RCCL                : ${PARALLEL_COMMUNICATOR_ENABLE_RCCL}")
message("  Adapters            : ${PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS}")
message("  Sanitizers          : ${PARALLEL_COMMUNICATOR_ENABLE_SANITIZER}")
message("  Coverage            : ${PARALLEL_COMMUNICATOR_ENABLE_COVERAGE}")
message("  Clang-tidy          : ${PARALLEL_COMMUNICATOR_ENABLE_CLANGTIDY}")
message("  IWYU                : ${PARALLEL_COMMUNICATOR_ENABLE_IWYU}")
message("  Cache               : ${PARALLEL_COMMUNICATOR_ENABLE_CACHE} \
(${PARALLEL_COMMUNICATOR_CACHE_BACKEND})"
)
message("  Icecc               : ${PARALLEL_COMMUNICATOR_ENABLE_ICECC}")
message("  LTO mode            : ${PARALLEL_COMMUNICATOR_LTO_MODE}")
