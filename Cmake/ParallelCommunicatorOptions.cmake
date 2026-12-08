# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# Apply the Logging-style toolchain options to one ParallelCommunicator target.
function(parallel_communicator_apply_target target_name)
  parallel_communicator_target_apply_lto("${target_name}" PARALLEL_COMMUNICATOR)
  parallel_communicator_find_linker(
    "${PARALLEL_COMMUNICATOR_LINKER_CHOICE}" "${target_name}"
    PARALLEL_COMMUNICATOR_LTO_MODE
  )
  parallel_communicator_target_apply_cache(
    "${target_name}" PARALLEL_COMMUNICATOR_ENABLE_CACHE
    PARALLEL_COMMUNICATOR_CACHE_BACKEND
  )
  parallel_communicator_target_optional_icecc(
    "${target_name}" PARALLEL_COMMUNICATOR_ENABLE_ICECC
  )
  if(PARALLEL_COMMUNICATOR_ENABLE_CLANGTIDY)
    include(clang_tidy)
    parallel_communicator_target_clang_tidy("${target_name}"
                             "${PARALLEL_COMMUNICATOR_ENABLE_FIX}"
    )
  endif()
  if(PARALLEL_COMMUNICATOR_ENABLE_IWYU)
    include(iwyu)
    parallel_communicator_apply_iwyu("${target_name}")
  endif()
  set_target_properties(
    "${target_name}"
    PROPERTIES CXX_STANDARD "${PARALLEL_COMMUNICATOR_CXX_STANDARD}"
               CXX_STANDARD_REQUIRED ON
               CXX_EXTENSIONS OFF
               POSITION_INDEPENDENT_CODE ON
               VERSION "${PARALLEL_COMMUNICATOR_VERSION}"
               SOVERSION 1
               FOLDER Parallel
  )
endfunction()

# Static builds expand PARALLEL_COMMUNICATOR_API to nothing. Shared builds
# export the library being compiled and import every other module.
function(parallel_communicator_export_definitions target_name)
  if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions("${target_name}" PUBLIC
                               PARALLEL_COMMUNICATOR_STATIC_DEFINE
    )
    return()
  endif()
  if(target_name STREQUAL "ParallelSystem")
    set(_building PARALLEL_COMMUNICATOR_BUILDING_SYSTEM)
  elseif(target_name STREQUAL "ParallelCore")
    set(_building PARALLEL_COMMUNICATOR_BUILDING_CORE)
  elseif(target_name STREQUAL "ParallelMPI")
    set(_building PARALLEL_COMMUNICATOR_BUILDING_MPI)
  elseif(target_name STREQUAL "ParallelMPI4Py")
    set(_building PARALLEL_COMMUNICATOR_BUILDING_MPI4PY)
  elseif(target_name STREQUAL "ParallelApi")
    set(_building PARALLEL_COMMUNICATOR_BUILDING_API)
  elseif(target_name STREQUAL "ParallelApiMPI")
    set(_building PARALLEL_COMMUNICATOR_BUILDING_API_MPI)
  elseif(target_name STREQUAL "ParallelApiGloo")
    set(_building PARALLEL_COMMUNICATOR_BUILDING_API_GLOO)
  elseif(target_name STREQUAL "ParallelApiNCCL")
    set(_building PARALLEL_COMMUNICATOR_BUILDING_API_NCCL)
  elseif(target_name STREQUAL "ParallelApiRCCL")
    set(_building PARALLEL_COMMUNICATOR_BUILDING_API_RCCL)
  else()
    message(FATAL_ERROR "No export define for ${target_name}")
  endif()
  target_compile_definitions(
    "${target_name}" PUBLIC PARALLEL_COMMUNICATOR_SHARED_DEFINE PRIVATE
                            "${_building}"
  )
endfunction()
