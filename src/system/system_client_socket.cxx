// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "system_client_socket.h"

#include "exception.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(system_client_socket);

//-----------------------------------------------------------------------------
system_client_socket::system_client_socket()
{
    this->ConnectingSide = false;
}

//-----------------------------------------------------------------------------
system_client_socket::~system_client_socket() = default;

//-----------------------------------------------------------------------------
int system_client_socket::ConnectToServer(const char* hostName, int port)
{
    if (this->SocketDescriptor != -1)
    {
        MACRO_LOG_WARNING("Client connection already exists. Closing it.");
        this->CloseSocket(this->SocketDescriptor);
        this->SocketDescriptor = -1;
    }

    this->SocketDescriptor = this->CreateSocket();
    if (this->SocketDescriptor == -1)
    {
        MACRO_THROW("Failed to create socket.");
        return -1;
    }

    if (this->Connect(this->SocketDescriptor, hostName, port) == -1)
    {
        this->CloseSocket(this->SocketDescriptor);
        this->SocketDescriptor = -1;

        MACRO_THROW("Failed to connect to server " << hostName << ":" << port);
        return -1;
    }

    this->ConnectingSide = true;
    return 0;
}
}  // namespace parallel_communicator
