# xsigma_add_test_mpi(ParallelMPICxxTests-MPI tests no_data_tests TestPProbe.cxx
# )

xsigma_add_test_mpi(
  ParallelMPICxxTests-MPI no_data_tests
  # GenericCommunicator.cxx
  MPIController.cxx PDirectory.cxx PSystemTools.cxx)

set(ParallelMPICxxTests-MPI_NUMPROCS 2)
xsigma_add_test_mpi(ParallelMPICxxTests-MPI 2_proc_tests
                   TestNonBlockingCommunication.cxx TestProcess.cxx)

set(all_tests ${tests} ${no_data_tests} ${2_proc_tests})
xsigma_test_cxx_executable(ParallelMPICxxTests-MPI all_tests
                          ExerciseMultiProcessController.cxx)
