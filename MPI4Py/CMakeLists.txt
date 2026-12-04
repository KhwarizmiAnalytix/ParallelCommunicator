set(classes xsigmaMPI4PyCommunicator)

xsigma_module_add_module(XSIGMA::ParallelMPI4Py CLASSES ${classes})

set_target_properties(ParallelMPI4Py PROPERTIES FOLDER Parallel)
