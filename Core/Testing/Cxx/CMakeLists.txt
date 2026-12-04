xsigma_add_test_cxx(
  ParallelCoreCxxTests tests NO_DATA NO_VALID NO_OUTPUT
  # TestFieldDataSerialization.cxx
  TestThreadedTaskQueue.cxx)
xsigma_test_cxx_executable(ParallelCoreCxxTests tests)
set_target_properties(ParallelCoreCxxTests PROPERTIES FOLDER Tests)

if(PYTHON_EXECUTABLE)
  xsigma_module_test_executable(ParallelCore-TestSocketCommunicator
                               TestSocketCommunicator.cxx)

  add_test(
    NAME ParallelCore-TestSocketCommunicator
    COMMAND
      ${PYTHON_EXECUTABLE} ${XSIGMA_SOURCE_DIR}/CMake/xsigmaTestDriver.py
      # indicate that the processes are not run sequentially,
      --process $<TARGET_FILE:ParallelCore-TestSocketCommunicator> -T
      ${_xsigma_build_TEST_OUTPUT_DIRECTORY} --server --process
      $<TARGET_FILE:ParallelCore-TestSocketCommunicator> -T
      ${_xsigma_build_TEST_OUTPUT_DIRECTORY})

  set_target_properties(ParallelCore-TestSocketCommunicator PROPERTIES FOLDER
                                                                       Tests)
endif()
