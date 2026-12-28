# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# MPI tests are registered only when ParallelMPI is built.

set(_pc_test_dir "${CMAKE_CURRENT_BINARY_DIR}/drivers")
file(MAKE_DIRECTORY "${_pc_test_dir}")

# Open MPI refuses a launch that asks for more ranks than detected slots.
# GitHub-hosted runners have two slots, and the four-rank tests need four. The
# version text may arrive on stdout or stderr, and Open MPI 5's --help does not
# mention the flag, so also match the include path FindMPI reports.
set(_pc_mpiexec_extra "")
set(_pc_mpiexec_version "")
if(MPIEXEC_EXECUTABLE)
  execute_process(
    COMMAND "${MPIEXEC_EXECUTABLE}" --version OUTPUT_VARIABLE _pc_mpiexec_out
    ERROR_VARIABLE _pc_mpiexec_err
  )
  string(CONCAT _pc_mpiexec_version "${_pc_mpiexec_out}" "${_pc_mpiexec_err}")
endif()
set(_pc_mpi_identity "${_pc_mpiexec_version} ${MPIEXEC_EXECUTABLE} \
${MPI_CXX_COMPILER_INCLUDE_DIRS} ${MPI_C_HEADER_DIR}"
)
if(_pc_mpi_identity MATCHES "Open MPI|[Oo]pen-?mpi")
  set(_pc_mpiexec_extra "--oversubscribe")
endif()
message(STATUS "MPI launcher extra: '${_pc_mpiexec_extra}'")

function(parallel_communicator_add_legacy_test source_file entrypoint)
  cmake_parse_arguments(
    ARG "MPI" "MODULE" "EXTRA_SOURCES;LINK;INCLUDES" ${ARGN}
  )
  get_filename_component(_name "${source_file}" NAME_WE)
  set(_sources "${CMAKE_CURRENT_SOURCE_DIR}/${source_file}")
  set(_driver "${_pc_test_dir}/${_name}_main.cxx")
  file(WRITE "${_driver}"
       "extern int ${entrypoint}(int, char*[]);\nint main(int argc, char** \
argv)\n{\n  return ${entrypoint}(argc, argv);\n}\n"
  )
  list(APPEND _sources "${_driver}")
  if(ARG_EXTRA_SOURCES)
    list(APPEND _sources ${ARG_EXTRA_SOURCES})
  endif()
  add_executable(${_name} ${_sources})
  target_link_libraries(${_name} PRIVATE ${ARG_LINK})
  target_include_directories(
    ${_name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
                     "${CMAKE_SOURCE_DIR}/include/common" ${ARG_INCLUDES}
  )
  set_target_properties(${_name} PROPERTIES FOLDER Tests)
  if(ARG_MPI)
    add_test(NAME ${_name}
             COMMAND ${MPIEXEC_EXECUTABLE} ${_pc_mpiexec_extra}
                     ${MPIEXEC_NUMPROC_FLAG} 2 $<TARGET_FILE:${_name}>
    )
  else()
    add_test(NAME ${_name} COMMAND ${_name})
  endif()
  set(_labels ParallelCommunicator)
  if(ARG_MODULE)
    list(APPEND _labels "${ARG_MODULE}")
  endif()
  set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "${_labels}")
endfunction()

parallel_communicator_add_legacy_test(
  TestDirectory.cxx TestDirectory LINK ParallelCommunicator::ParallelSystem
  MODULE ParallelSystem
)
parallel_communicator_add_legacy_test(
  TestUnsignedIntScalarTag.cxx TestUnsignedIntScalarTag LINK
  ParallelCommunicator::ParallelCore MODULE ParallelCore
)
if(PARALLEL_COMMUNICATOR_ENABLE_GRPC)
  parallel_communicator_add_legacy_test(
    TestGrpcRmi.cxx TestGrpcRmi LINK ParallelCommunicator::ParallelCore MODULE
    ParallelCore
  )
endif()
parallel_communicator_add_legacy_test(
  TestStore.cxx TestStore LINK ParallelCommunicator::ParallelApi MODULE
  ParallelApi
)
parallel_communicator_add_legacy_test(
  TestEuropeanCall.cxx
  TestEuropeanCall
  EXTRA_SOURCES
  "${CMAKE_SOURCE_DIR}/Examples/european_call_pricing.cxx"
  INCLUDES
  "${CMAKE_SOURCE_DIR}/Examples"
  LINK
  ParallelCommunicator::ParallelApi
  MODULE
  ParallelApi
)
parallel_communicator_add_legacy_test(
  TestTracedCommunicator.cxx TestTracedCommunicator LINK
  ParallelCommunicator::ParallelApi MODULE ParallelApi
)

# Sibling-library adapters (phase 7), opt-in. Serialization is header-only and
# found through its repository root; Memory is found as an installed package
# (pass its prefix through CMAKE_PREFIX_PATH). Memory's package config requires
# Logging::Logging; when the Logging build tree cannot be packaged (its own
# toolchain issues), point the two Logging variables at a built library and the
# repository root and the target is provided here.
if(PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS
   AND PARALLEL_COMMUNICATOR_LOGGING_ROOT
   AND PARALLEL_COMMUNICATOR_LOGGING_LIBRARY
   AND NOT TARGET Logging::Logging
)
  add_library(Logging::Logging SHARED IMPORTED GLOBAL)
  set_target_properties(
    Logging::Logging
    PROPERTIES IMPORTED_LOCATION "${PARALLEL_COMMUNICATOR_LOGGING_LIBRARY}"
               INTERFACE_INCLUDE_DIRECTORIES
               "${PARALLEL_COMMUNICATOR_LOGGING_ROOT};\
${PARALLEL_COMMUNICATOR_LOGGING_ROOT}/include"
  )
endif()
if(PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS)
  find_package(Memory CONFIG QUIET)
  if(Memory_FOUND)
    parallel_communicator_add_legacy_test(
      TestMemoryAdapter.cxx
      TestMemoryAdapter
      LINK
      ParallelCommunicator::ParallelApi
      Memory::Memory
      MODULE
      ParallelApi
    )
  endif()
  if(TARGET ParallelCommunicator::ParallelApiMPI)
    find_package(LinearAlgebra CONFIG QUIET)
    if(LinearAlgebra_FOUND)
      parallel_communicator_add_legacy_test(
        TestLinearAlgebraAdapter.cxx TestLinearAlgebraAdapter MPI LINK
        ParallelCommunicator::ParallelApiMPI LinearAlgebra::LinearAlgebra
      )
    endif()
  endif()
endif()
if(PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS
   AND PARALLEL_COMMUNICATOR_SERIALIZATION_ROOT
   AND TARGET ParallelCommunicator::ParallelApiMPI
)
  parallel_communicator_add_legacy_test(
    TestSerializationAdapter.cxx
    TestSerializationAdapter
    MPI
    LINK
    ParallelCommunicator::ParallelApiMPI
    INCLUDES
    "${PARALLEL_COMMUNICATOR_SERIALIZATION_ROOT}/include"
  )
endif()

set(_conformance "${CMAKE_CURRENT_SOURCE_DIR}/CommunicatorConformance.cxx")
parallel_communicator_add_legacy_test(
  TestCommunicatorConformance.cxx
  TestCommunicatorConformance
  EXTRA_SOURCES
  "${_conformance}"
  LINK
  ParallelCommunicator::ParallelApi
  MODULE
  ParallelApi
)
if(TARGET ParallelCommunicator::ParallelApiMPI)
  parallel_communicator_add_legacy_test(
    TestCommunicatorConformanceMpi.cxx
    TestCommunicatorConformanceMpi
    MPI
    EXTRA_SOURCES
    "${_conformance}"
    LINK
    ParallelCommunicator::ParallelApiMPI
  )
  # The function registers the executable on 2 ranks; add 1 and 4.
  add_test(
    NAME TestCommunicatorConformanceMpi_np1
    COMMAND ${MPIEXEC_EXECUTABLE} ${_pc_mpiexec_extra} ${MPIEXEC_NUMPROC_FLAG}
            1 $<TARGET_FILE:TestCommunicatorConformanceMpi>
  )
  add_test(
    NAME TestCommunicatorConformanceMpi_np4
    COMMAND ${MPIEXEC_EXECUTABLE} ${_pc_mpiexec_extra} ${MPIEXEC_NUMPROC_FLAG}
            4 $<TARGET_FILE:TestCommunicatorConformanceMpi>
  )
  set_tests_properties(
    TestCommunicatorConformanceMpi_np1 TestCommunicatorConformanceMpi_np4
    PROPERTIES TIMEOUT 120 LABELS "ParallelCommunicator"
  )
  parallel_communicator_add_legacy_test(
    TestEuropeanCallMpi.cxx
    TestEuropeanCallMpi
    MPI
    EXTRA_SOURCES
    "${CMAKE_SOURCE_DIR}/Examples/european_call_pricing.cxx"
    INCLUDES
    "${CMAKE_SOURCE_DIR}/Examples"
    LINK
    ParallelCommunicator::ParallelApiMPI
  )
  add_test(NAME TestEuropeanCallMpi_np4
           COMMAND ${MPIEXEC_EXECUTABLE} ${_pc_mpiexec_extra}
                   ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:TestEuropeanCallMpi>
  )
  set_tests_properties(
    TestEuropeanCallMpi_np4 PROPERTIES TIMEOUT 120 LABELS
                                       "ParallelCommunicator"
  )
  parallel_communicator_add_legacy_test(
    TestMpiRuntimeLifecycle.cxx TestMpiRuntimeLifecycle MPI LINK
    ParallelCommunicator::ParallelApiMPI
  )
  parallel_communicator_add_legacy_test(
    TestMpiRuntimeExternal.cxx TestMpiRuntimeExternal MPI LINK
    ParallelCommunicator::ParallelApiMPI
  )
endif()
if(TARGET ParallelCommunicator::ParallelApiGloo)
  parallel_communicator_add_legacy_test(
    TestCommunicatorConformanceGloo.cxx TestCommunicatorConformanceGloo
    EXTRA_SOURCES "${_conformance}" LINK ParallelCommunicator::ParallelApiGloo
  )
endif()
if(TARGET ParallelCommunicator::ParallelMPI)
  set(_exercise
      "${CMAKE_CURRENT_SOURCE_DIR}/ExerciseMultiProcessController.cxx"
  )
  set(_mpi_tests MPIController.cxx TestNonBlockingCommunication.cxx
                 TestProcess.cxx
  )
  foreach(_mpi_test ${_mpi_tests})
    get_filename_component(_entry "${_mpi_test}" NAME_WE)
    parallel_communicator_add_legacy_test(
      ${_mpi_test}
      ${_entry}
      MPI
      EXTRA_SOURCES
      "${_exercise}"
      LINK
      ParallelCommunicator::ParallelMPI
    )
  endforeach()
  if(PARALLEL_COMMUNICATOR_ENABLE_GRPC)
    parallel_communicator_add_legacy_test(
      TestGrpcRmiMpi.cxx TestGrpcRmiMpi MPI LINK
      ParallelCommunicator::ParallelMPI
    )
    # The helper launches 2 ranks. Four ranks makes the binary tree forward.
    add_test(NAME TestGrpcRmiMpi_np4
             COMMAND ${MPIEXEC_EXECUTABLE} ${_pc_mpiexec_extra}
                     ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:TestGrpcRmiMpi>
    )
    set_tests_properties(
      TestGrpcRmiMpi_np4 PROPERTIES TIMEOUT 120 LABELS "ParallelCommunicator"
    )
  endif()
endif()
