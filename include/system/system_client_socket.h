// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   system_client_socket
 * @brief   Encapsulates a client socket.
 */

#ifndef system_client_socket_h
#define system_client_socket_h

#include "system_socket.h"
namespace parallel_communicator
{
class system_server_socket;

#define PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM

class PARALLEL_COMMUNICATOR_API system_client_socket : public system_socket
{
public:
    MACRO_CORE_TYPE(system_client_socket, system_socket);
    static system_client_socket* New();

    /**
     * Connects to host. Returns 0 on success, -1 on error.
     */
    int ConnectToServer(const char* hostname, int port);

    //@{
    /**
     * Returns if the socket is on the connecting side (the side that requests a
     * ConnectToServer() or on the connected side (the side that was waiting for
     * the client to connect). This is used to disambiguate the two ends of a socket
     * connection.
     */
    MACRO_CORE_GET(ConnectingSide, bool);
    //@}

protected:
    system_client_socket();
    ~system_client_socket() override;

    MACRO_CORE_SET(ConnectingSide, bool);
    bool ConnectingSide;
    friend class system_server_socket;

private:
    system_client_socket(const system_client_socket&) = delete;
    void operator=(const system_client_socket&)       = delete;
};
}  // namespace parallel_communicator
#endif
