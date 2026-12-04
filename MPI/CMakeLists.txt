set(classes xsigmaMPICommunicator xsigmaMPIController xsigmaMPIUtilities)

set(headers xsigmaMPI.h)

xsigma_module_add_module(XSIGMA::ParallelMPI CLASSES ${classes} HEADERS
                        ${headers})

set_target_properties(ParallelMPI PROPERTIES FOLDER Parallel)
