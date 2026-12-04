xsigma_module_find_package(PACKAGE Threads)

set(classes
    system_client_socket system_directory system_server_socket system_socket
    # system_socket_collection
    system_thread_messager)

include("${CMAKE_CURRENT_SOURCE_DIR}/xsigmaTestSocketFeatures.cmake")

set(system_socket_defines)
if(XSIGMA_HAVE_GETSOCKNAME_WITH_SOCKLEN_T)
  list(APPEND system_socket_defines "XSIGMA_HAVE_GETSOCKNAME_WITH_SOCKLEN_T")
endif()
if(XSIGMA_HAVE_SO_REUSEADDR)
  list(APPEND system_socket_defines "XSIGMA_HAVE_SO_REUSEADDR")
endif()
if(XSIGMA_NO_PLATFORM_SOCKETS)
  list(APPEND system_socket_defines "XSIGMA_SOCKET_FAKE_API")
endif()

set_source_files_properties(
  system_socket.cxx PROPERTIES COMPILE_DEFINITIONS "${system_socket_defines}")

xsigma_module_add_module(XSIGMA::System CLASSES ${classes})
xsigma_module_link(XSIGMA::System PRIVATE $<$<PLATFORM_ID:WIN32>:wsock32>
                  Threads::Threads)

set_target_properties(System PROPERTIES FOLDER Parallel)
