// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "system_server_socket.h"

#include "exception.h"
#include "system_client_socket.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(system_server_socket);

//-----------------------------------------------------------------------------
system_server_socket::system_server_socket() = default;

//-----------------------------------------------------------------------------
system_server_socket::~system_server_socket() = default;

//-----------------------------------------------------------------------------
int system_server_socket::GetServerPort()
{
    if (!this->GetConnected())
    {
        return 0;
    }
    return this->GetPort(this->SocketDescriptor);
}

//-----------------------------------------------------------------------------
int system_server_socket::CreateServer(int port)
{
    if (this->SocketDescriptor != -1)
    {
        // MACRO_LOG_WARNING("Server Socket already exists. Closing old socket.");
        this->CloseSocket(this->SocketDescriptor);
        this->SocketDescriptor = -1;
    }
    this->SocketDescriptor = this->CreateSocket();
    if (this->SocketDescriptor < 0)
    {
        return -1;
    }
    if (this->BindSocket(this->SocketDescriptor, port) != 0 ||
        this->Listen(this->SocketDescriptor) != 0)
    {
        // failed to bind or listen.
        this->CloseSocket(this->SocketDescriptor);
        this->SocketDescriptor = -1;
        return -1;
    }
    // Success.
    return 0;
}

//-----------------------------------------------------------------------------
system_client_socket* system_server_socket::WaitForConnection(unsigned long msec /*=0*/)
{
    if (this->SocketDescriptor < 0)
    {
        MACRO_THROW("Server Socket not created yet!");
        return nullptr;
    }

    int ret = this->SelectSocket(this->SocketDescriptor, msec);
    if (ret == 0)
    {
        // Timed out.
        return nullptr;
    }
    if (ret == -1)
    {
        MACRO_THROW("Error selecting socket.");
        return nullptr;
    }
    int clientsock = this->Accept(this->SocketDescriptor);
    if (clientsock == -1)
    {
        MACRO_THROW("Failed to accept the socket.");
        return nullptr;
    }
    // Create a new system_client_socket and return it.
    system_client_socket* cs = system_client_socket::New();
    cs->SocketDescriptor     = clientsock;
    cs->SetConnectingSide(false);
    return cs;
}
}  // namespace parallel_communicator
