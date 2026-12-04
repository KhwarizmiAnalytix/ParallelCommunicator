# Legacy tests use the XSigma headers and, for MPI cases, mpiexec.
# TestFieldDataSerialization.cxx still includes field-data headers that are
# not part of this package, matching the previous module list which left it
# commented out. TestSocketCommunicator.cxx provides its own main.

if(NOT PARALLEL_COMMUNICATOR_XSIGMA_DIR)
  message(
    STATUS
      "ParallelCommunicator C++ tests skipped until PARALLEL_COMMUNICATOR_XSIGMA_DIR is set"
  )
  return()
endif()

set(_pc_test_dir "${CMAKE_CURRENT_BINARY_DIR}/drivers")
file(MAKE_DIRECTORY "${_pc_test_dir}")

function(parallel_communicator_add_legacy_test source_file entrypoint)
  cmake_parse_arguments(ARG "MPI" "" "EXTRA_SOURCES;LINK" ${ARGN})
  get_filename_component(_name "${source_file}" NAME_WE)
  set(_sources "${CMAKE_CURRENT_SOURCE_DIR}/${source_file}")
  if(NOT _name STREQUAL "TestSocketCommunicator")
    set(_driver "${_pc_test_dir}/${_name}_main.cxx")
    file(
      WRITE "${_driver}"
      "extern int ${entrypoint}(int, char*[]);\nint main(int argc, char** argv)\n{\n  return ${entrypoint}(argc, argv);\n}\n"
    )
    list(APPEND _sources "${_driver}")
  endif()
  if(ARG_EXTRA_SOURCES)
    list(APPEND _sources ${ARG_EXTRA_SOURCES})
  endif()
  add_executable(${_name} ${_sources})
  target_link_libraries(${_name} PRIVATE ${ARG_LINK})
  target_include_directories(
    ${_name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
                     "${CMAKE_SOURCE_DIR}/include/common"
  )
  set_target_properties(${_name} PROPERTIES FOLDER Tests)
  if(ARG_MPI)
    add_test(
      NAME ${_name}
      COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG} 2
              $<TARGET_FILE:${_name}>
    )
  else()
    add_test(NAME ${_name} COMMAND ${_name})
  endif()
  set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "ParallelCommunicator")
endfunction()

parallel_communicator_add_legacy_test(
  TestDirectory.cxx TestDirectory LINK ParallelCommunicator::ParallelSystem
)
parallel_communicator_add_legacy_test(
  TestThreadedTaskQueue.cxx TestThreadedTaskQueue LINK
  ParallelCommunicator::ParallelCore
)
parallel_communicator_add_legacy_test(
  TestSocketCommunicator.cxx main LINK ParallelCommunicator::ParallelCore
)

if(TARGET ParallelCommunicator::ParallelMPI)
  set(_exercise "${CMAKE_CURRENT_SOURCE_DIR}/ExerciseMultiProcessController.cxx")
  foreach(_mpi_test MPIController.cxx PDirectory.cxx PSystemTools.cxx
                     TestNonBlockingCommunication.cxx TestProcess.cxx
  )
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
endif()
