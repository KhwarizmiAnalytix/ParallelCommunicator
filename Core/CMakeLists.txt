set(classes
    parallel_communicator
    parallel_dummy_communicator
    parallel_dummy_controller
    parallel_multi_process_controller
    parallel_multi_process_stream
    parallel_directory
    parallel_process
    parallel_process_group
    parallel_system_tools
    parallel_socket_communicator
    parallel_socket_controller
    parallel_sub_communicator
    parallel_sub_group
    bounding_box)

set(template_classes parallel_threaded_task_queue)

include(xsigmaHashSource)
# Generate "parallel_socket_communicatorHash.h".

xsigma_hash_source(INPUT "parallel_socket_communicator.cxx" NAME
                  "parallel_socket_communicatorHash" HEADER_OUTPUT hash_header)

list(APPEND hash_header parallel_macros.h)

xsigma_module_add_module(
  XSIGMA::ParallelCore
  CLASSES
  ${classes}
  TEMPLATE_CLASSES
  ${template_classes}
  PRIVATE_HEADERS
  ${hash_header})

set_target_properties(ParallelCore PROPERTIES FOLDER Parallel)
