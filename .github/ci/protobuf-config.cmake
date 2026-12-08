# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# Ubuntu's libprotobuf-dev does not install a CMake package. gRPC's package
# still asks for Protobuf via find_dependency(CONFIG), so this file supplies
# the two targets this repository uses.
if(NOT TARGET protobuf::libprotobuf)
  find_library(_pc_protobuf_library NAMES protobuf REQUIRED)
  find_path(_pc_protobuf_include NAMES google/protobuf/message.h REQUIRED)
  add_library(protobuf::libprotobuf UNKNOWN IMPORTED)
  set_target_properties(
    protobuf::libprotobuf
    PROPERTIES IMPORTED_LOCATION "${_pc_protobuf_library}"
               INTERFACE_INCLUDE_DIRECTORIES "${_pc_protobuf_include}"
  )
endif()

if(NOT TARGET protobuf::protoc)
  find_program(_pc_protoc NAMES protoc REQUIRED)
  add_executable(protobuf::protoc IMPORTED)
  set_target_properties(
    protobuf::protoc PROPERTIES IMPORTED_LOCATION "${_pc_protoc}"
  )
endif()

set(Protobuf_FOUND TRUE)
set(Protobuf_VERSION "3.21.12")
