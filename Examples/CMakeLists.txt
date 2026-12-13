# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

add_executable(european_call european_call.cxx european_call_pricing.cxx)
target_include_directories(european_call PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(european_call PRIVATE ParallelCommunicator::ParallelApi)

if(TARGET ParallelCommunicator::ParallelApiMPI)
  add_executable(european_call_mpi european_call.cxx european_call_pricing.cxx)
  target_include_directories(
    european_call_mpi PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  target_link_libraries(
    european_call_mpi PRIVATE ParallelCommunicator::ParallelApiMPI
  )
  target_compile_definitions(european_call_mpi PRIVATE EUROPEAN_CALL_WITH_MPI=1)
endif()
