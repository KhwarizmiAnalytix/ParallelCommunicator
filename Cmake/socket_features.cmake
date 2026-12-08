# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# See if we need to link the socket library
include(CheckLibraryExists)
include(CheckSymbolExists)

check_library_exists("socket" getsockname "" HAVE_LIBSOCKET)

if(NOT DEFINED HAVE_GETSOCKNAME_WITH_SOCKLEN_T)
  set(GETSOCKNAME_LIBS)
  if(HAVE_LIBSOCKET)
    list(APPEND GETSOCKNAME_LIBS "socket")
  endif()
  message(STATUS "Checking for getsockname with socklen_t")
  try_compile(
    HAVE_GETSOCKNAME_WITH_SOCKLEN_T_COMPILED
    ${CMAKE_CURRENT_BINARY_DIR}/CMakeTmp/SocklenT
    ${CMAKE_CURRENT_LIST_DIR}/socklen_t.cxx
    CMAKE_FLAGS "-DLINK_LIBRARIES:STRING=${GETSOCKNAME_LIBS}"
    OUTPUT_VARIABLE OUTPUT)
  if(HAVE_GETSOCKNAME_WITH_SOCKLEN_T_COMPILED)
    set(parallel_communicator_getsockname_with_socklen_t_detection "success")
    set(parallel_communicator_have_getsockname_with_socklen_t 1)
  else()
    set(parallel_communicator_getsockname_with_socklen_t_detection "failed")
    set(parallel_communicator_have_getsockname_with_socklen_t 0)
  endif()
  message(
    STATUS
      "Checking for getsockname with socklen_t -- ${parallel_communicator_have_getsockname_with_socklen_t}"
  )
  set(HAVE_GETSOCKNAME_WITH_SOCKLEN_T
      ${parallel_communicator_have_getsockname_with_socklen_t}
      CACHE INTERNAL "Support for getsockname with socklen_t")
  file(APPEND "${CMAKE_BINARY_DIR}/CMakeFiles/CMakeOutput.log"
       "Determining if getsockname accepts socklen_t type  "
       "completed with the following output:\n" "${OUTPUT}\n")
endif()

# e.g. IBM BlueGene/L doesn't have SO_REUSEADDR, because "setsockopt is not
# needed for BlueGene/L applications" according to the BlueGene/L Application
# Development handbook
check_symbol_exists(SO_REUSEADDR "sys/types.h;sys/socket.h"
                    HAVE_SO_REUSEADDR)
