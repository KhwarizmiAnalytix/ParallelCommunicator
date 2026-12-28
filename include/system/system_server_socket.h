// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   system_server_socket
 * @brief   Encapsulate a socket that accepts connections.
 *
 *
 */

#ifndef system_server_socket_h
#define system_server_socket_h

#include "system_socket.h"

namespace parallel_communicator
{
class system_client_socket;

#define PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM

class PARALLEL_COMMUNICATOR_API system_server_socket : public system_socket
{
public:
    MACRO_CORE_TYPE(system_server_socket, system_socket);
    static system_server_socket* New();

    /**
     * Creates a server socket at a given port and binds to it.
     * Returns -1 on error. 0 on success.
     */
    int CreateServer(int port);

    /**
     * Waits for a connection. When a connection is received
     * a new system_client_socket object is created and returned.
     * Returns nullptr on timeout.
     */
    system_client_socket* WaitForConnection(unsigned long msec = 0);

    /**
     * Returns the port on which the server is running.
     */
    int GetServerPort();

protected:
    system_server_socket();
    ~system_server_socket() override;

private:
    system_server_socket(const system_server_socket&) = delete;
    void operator=(const system_server_socket&)       = delete;
};
}  // namespace parallel_communicator
#endif
