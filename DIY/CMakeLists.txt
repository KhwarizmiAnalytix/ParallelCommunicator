set(classes diy_utilities diy_explicit_assigner)

xsigma_module_add_module(XSIGMA::ParallelDIY CLASSES ${classes})

xsigma_module_definitions(XSIGMA::ParallelDIY PUBLIC DIY_NO_THREADS)

#xsigma_module_compile_features(XSIGMA::ParallelDIY PUBLIC cxx_std_11)
set_target_properties(ParallelDIY PROPERTIES FOLDER Parallel)
