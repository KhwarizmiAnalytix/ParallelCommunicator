
#include "system_socket.h"

#include "Core/util/exception.h"

// The XSIGMA_SOCKET_FAKE_API definition is given to the compiler
// command line by CMakeLists.txt if there is no real sockets
// interface available.  When this macro is defined we simply make
// every method return failure.
//
// Perhaps we should add a method to query at runtime whether a real
// sockets interface is available.

#ifndef XSIGMA_SOCKET_FAKE_API
#if defined(_WIN32) && !defined(__CYGWIN__)
#define XSIGMA_WINDOWS_FULL
#include "common/core_windows.h"
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#endif
#endif

#if defined(_WIN32) && !defined(__CYGWIN__)

// TODO : document why we restrict to v1.1
#define WSA_VERSION MAKEWORD(1, 1)

#define MACRO_CLOSE_SOCKET(sock) (closesocket(sock))
#define MACRO_SYSTEM_ERROR (WSAGetLastError())
#define MACRO_SYSTEM_STR_ERROR(_num) (wsaStrerror(_num))
#define MACRO_SYSTEM_ERROR_ID(_id) (WSA##_id)
#define MACRO_SYSTEM_ERROR_RETURN (SOCKET_ERROR)

#else

#define MACRO_CLOSE_SOCKET(sock) (close(sock))
#define MACRO_SYSTEM_ERROR (errno)
#define MACRO_SYSTEM_STR_ERROR(_num) (strerror(_num))
#define MACRO_SYSTEM_ERROR_ID(_id) (_id)
#define MACRO_SYSTEM_ERROR_RETURN (-1)

#endif

// This macro wraps a system function call(_call),
// restarting the call in case it was interrupted
// by a signal (EINTR).
#define MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(_call, _ret) \
    do                                                     \
    {                                                      \
        (_ret) = (_call);                                  \
    } while (((_ret) == MACRO_SYSTEM_ERROR_RETURN) &&      \
             (MACRO_SYSTEM_ERROR == MACRO_SYSTEM_ERROR_ID(EINTR)));

// use when _str may be a null pointer but _fallback is not.
#define MACRO_SYSTEM_SAFE_STR(_str, _fallback) ((_str) ? (_str) : (_fallback))

// convert error number to string and report via XSIGMA_THROW.
#define MACRO_SYSTEM_SOCKET_ERROR(_eno, _message)                                                 \
    XSIGMA_THROW(                                                                                 \
        (_message) << " " << MACRO_SYSTEM_SAFE_STR(MACRO_SYSTEM_STR_ERROR(_eno), "unknown error") \
                   << ".");

// convert error number to string and report via XSIGMA_LOG_WARNING
#define MACRO_SYSTEM_SOCKET_GENERIC_ERROR(_message)                                    \
    XSIGMA_LOG_WARNING(                                                                \
        (_message) << " "                                                              \
                   << MACRO_SYSTEM_SAFE_STR(                                           \
                          MACRO_SYSTEM_STR_ERROR(MACRO_SYSTEM_ERROR), "unknown error") \
                   << ".");

// on windows strerror doesn't handle socket error codes
#if defined(_WIN32) && !defined(__CYGWIN__)
static const char* wsaStrerror(int wsaeid)
{
    static char buf[256] = {'\0'};
    int         ok;
    ok = FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM, 0, wsaeid, 0, buf, 256, 0);
    if (!ok)
    {
        return 0;
    }
    return buf;
}
#endif

namespace xsigma
{
// xsigmaStandardNewMacro(system_socket);

//-----------------------------------------------------------------------------
system_socket::system_socket()
{
    this->SocketDescriptor = -1;
}

//-----------------------------------------------------------------------------
system_socket::~system_socket()
{
    if (this->SocketDescriptor != -1)
    {
        this->CloseSocket(this->SocketDescriptor);
        this->SocketDescriptor = -1;
    }
}

//-----------------------------------------------------------------------------
int system_socket::CreateSocket()
{
#ifndef XSIGMA_SOCKET_FAKE_API
    int sock;
    MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(socket(AF_INET, SOCK_STREAM, 0), sock);
    if (sock == MACRO_SYSTEM_ERROR_RETURN)
    {
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to socket.");
        return -1;
    }

    // Elimate windows 0.2 second delay sending (buffering) data.
    int on = 1;
    int iErr;
    MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(
        setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (char*)&on, sizeof(on)), iErr);
    if (iErr == MACRO_SYSTEM_ERROR_RETURN)
    {
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to setsockopt.");
        return -1;
    }

    return sock;
#else
    return -1;
#endif
}

//-----------------------------------------------------------------------------
void system_socket::CloseSocket()
{
    this->CloseSocket(this->SocketDescriptor);
    this->SocketDescriptor = -1;
}

//-----------------------------------------------------------------------------
int system_socket::BindSocket(int socketdescriptor, int port)
{
#ifndef XSIGMA_SOCKET_FAKE_API
    struct sockaddr_in server;

    server.sin_family      = AF_INET;
    server.sin_addr.s_addr = INADDR_ANY;
    server.sin_port        = htons(port);
    // Allow the socket to be bound to an address that is already in use
    int opt  = 1;
    int iErr = ~MACRO_SYSTEM_ERROR_RETURN;
#ifdef _WIN32
    MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(
        setsockopt(socketdescriptor, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(int)), iErr);
#elif defined(XSIGMA_HAVE_SO_REUSEADDR)
    MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(
        setsockopt(socketdescriptor, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(int)), iErr);
#endif
    if (iErr == MACRO_SYSTEM_ERROR_RETURN)
    {
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to setsockopt.");
        return -1;
    }

    MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(
        bind(socketdescriptor, reinterpret_cast<sockaddr*>(&server), sizeof(server)), iErr);
    if (iErr == MACRO_SYSTEM_ERROR_RETURN)
    {
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to bind.");
        return -1;
    }

    return 0;
#else
    static_cast<void>(socketdescriptor);
    static_cast<void>(port);
    return -1;
#endif
}

//-----------------------------------------------------------------------------
int system_socket::Accept(int socketdescriptor)
{
#ifndef XSIGMA_SOCKET_FAKE_API
    if (socketdescriptor < 0)
    {
        XSIGMA_THROW("Invalid descriptor.");
        return -1;
    }

    int newDescriptor;
    MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(
        accept(socketdescriptor, nullptr, nullptr), newDescriptor);
    if (newDescriptor == MACRO_SYSTEM_ERROR_RETURN)
    {
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to accept.");
        return -1;
    }

    return newDescriptor;
#else
    static_cast<void>(socketdescriptor);
    return -1;
#endif
}

//-----------------------------------------------------------------------------
int system_socket::Listen(int socketdescriptor)
{
#ifndef XSIGMA_SOCKET_FAKE_API
    if (socketdescriptor < 0)
    {
        XSIGMA_THROW("Invalid descriptor.");
        return -1;
    }

    int iErr;
    MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(listen(socketdescriptor, 1), iErr);
    if (iErr == MACRO_SYSTEM_ERROR_RETURN)
    {
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to listen.");
        return -1;
    }

    return 0;
#else
    static_cast<void>(socketdescriptor);
    return -1;
#endif
}

//-----------------------------------------------------------------------------
int system_socket::SelectSocket(int socketdescriptor, unsigned long msec)
{
#ifndef XSIGMA_SOCKET_FAKE_API
    if (socketdescriptor < 0)
    {
        XSIGMA_THROW("Invalid descriptor.");
        return -1;
    }

    fd_set rset;
    int    res;
    do
    {
        struct timeval  tval;
        struct timeval* tvalptr = nullptr;
        if (msec > 0)
        {
            tval.tv_sec  = msec / 1000;
            tval.tv_usec = (msec % 1000) * 1000;
            tvalptr      = &tval;
        }

        FD_ZERO(&rset);
        FD_SET(socketdescriptor, &rset);

        // block until socket is readable.
        res = select(socketdescriptor + 1, &rset, nullptr, nullptr, tvalptr);
    } while ((res == MACRO_SYSTEM_ERROR_RETURN) &&
             (MACRO_SYSTEM_ERROR == MACRO_SYSTEM_ERROR_ID(EINTR)));

    if (res == 0)
    {
        // time out
        return 0;
    }
    else if (res == MACRO_SYSTEM_ERROR_RETURN)
    {
        // error in the call
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to select.");
        return -1;
    }
    else if (!FD_ISSET(socketdescriptor, &rset))
    {
        XSIGMA_THROW("Socket error in select. Descriptor not selected.");
        return -1;
    }

    // NOTE: not checking for pending errors,these will be handled
    // in the next call to read/recv

    // The indicated socket has some activity on it.
    return 1;
#else
    static_cast<void>(socketdescriptor);
    static_cast<void>(msec);
    return -1;
#endif
}

//-----------------------------------------------------------------------------
int system_socket::SelectSockets(
    const int* sockets_to_select, int size, unsigned long msec, int* selected_index)
{
#ifndef XSIGMA_SOCKET_FAKE_API

    *selected_index = -1;

    if (size < 0)
    {
        XSIGMA_LOG_WARNING("Can't select fewer than 0.");
        return -1;
    }

    fd_set rset;
    int    res = -1;
    do
    {
        struct timeval  tval;
        struct timeval* tvalptr = nullptr;
        if (msec > 0)
        {
            tval.tv_sec  = msec / 1000;
            tval.tv_usec = (msec % 1000) * 1000;
            tvalptr      = &tval;
        }

        FD_ZERO(&rset);
        int max_fd = -1;
        for (int i = 0; i < size; i++)
        {
            FD_SET(sockets_to_select[i], &rset);
            max_fd = (sockets_to_select[i] > max_fd ? sockets_to_select[i] : max_fd);
        }

        // block until one socket is ready to read.
        res = select(max_fd + 1, &rset, nullptr, nullptr, tvalptr);
    } while ((res == MACRO_SYSTEM_ERROR_RETURN) &&
             (MACRO_SYSTEM_ERROR == MACRO_SYSTEM_ERROR_ID(EINTR)));

    if (res == 0)
    {
        // time out
        return 0;
    }
    else if (res == MACRO_SYSTEM_ERROR_RETURN)
    {
        // error in the call
        MACRO_SYSTEM_SOCKET_GENERIC_ERROR("Socket error in call to select.");
        return -1;
    }

    // find the first socket which has some activity.
    for (int i = 0; i < size; i++)
    {
        if (FD_ISSET(sockets_to_select[i], &rset))
        {
            // NOTE: not checking for pending errors, these
            // will be handled in the next call to read/recv

            *selected_index = i;
            return 1;
        }
    }

    // no activity on any of the sockets
    XSIGMA_LOG_WARNING("Socket error in select. No descriptor selected.");
    return -1;
#else
    static_cast<void>(sockets_to_select);
    static_cast<void>(size);
    static_cast<void>(msec);
    static_cast<void>(selected_index);
    return -1;
#endif
}

//-----------------------------------------------------------------------------
int system_socket::Connect(int socketdescriptor, const char* hostName, int port)
{
#ifndef XSIGMA_SOCKET_FAKE_API
    if (socketdescriptor < 0)
    {
        XSIGMA_THROW("Invalid descriptor.");
        return -1;
    }

    struct hostent* hp;
    hp = gethostbyname(hostName);
    if (!hp)
    {
        unsigned long addr = inet_addr(hostName);
        hp                 = gethostbyaddr((char*)&addr, sizeof(addr), AF_INET);
    }
    if (!hp)
    {
        XSIGMA_THROW("Unknown host: " << hostName);
        return -1;
    }

    struct sockaddr_in name;
    name.sin_family = AF_INET;
    memcpy(&name.sin_addr, hp->h_addr, hp->h_length);
    name.sin_port = htons(port);

    int iErr = connect(socketdescriptor, reinterpret_cast<sockaddr*>(&name), sizeof(name));
    if ((iErr == MACRO_SYSTEM_ERROR_RETURN) && (MACRO_SYSTEM_ERROR == MACRO_SYSTEM_ERROR_ID(EINTR)))
    {
        // Restarting an interrupted connect call only works on linux,
        // other unix require a call to select which blocks until the
        // connection is complete.
        // See Stevens 2d ed, 15.4 p413, "interrupted connect"
        iErr = this->SelectSocket(socketdescriptor, 0);
        if (iErr == -1)
        {
            // SelectSocket doesn't test for pending errors.
            int pendingErr;
#if defined(XSIGMA_HAVE_GETSOCKNAME_WITH_SOCKLEN_T)
            socklen_t pendingErrLen = sizeof(pendingErr);
#else
            int pendingErrLen = sizeof(pendingErr);
#endif

            MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(
                getsockopt(
                    socketdescriptor, SOL_SOCKET, SO_ERROR, (char*)&pendingErr, &pendingErrLen),
                iErr);
            if (iErr == MACRO_SYSTEM_ERROR_RETURN)
            {
                MACRO_SYSTEM_SOCKET_ERROR(
                    MACRO_SYSTEM_ERROR, "Socket error in call to getsockopt.");
                return -1;
            }
            else if (pendingErr)
            {
                MACRO_SYSTEM_SOCKET_ERROR(pendingErr, "Socket error pending from call to connect.");
                return -1;
            }
        }
    }
    else if (iErr == MACRO_SYSTEM_ERROR_RETURN)
    {
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to connect.");
        return -1;
    }

    return 0;
#else
    static_cast<void>(socketdescriptor);
    static_cast<void>(hostName);
    static_cast<void>(port);
    return -1;
#endif
}

//-----------------------------------------------------------------------------
int system_socket::GetPort(int sock)
{
#ifndef XSIGMA_SOCKET_FAKE_API
    struct sockaddr_in sockinfo;
    memset(&sockinfo, 0, sizeof(sockinfo));
#if defined(XSIGMA_HAVE_GETSOCKNAME_WITH_SOCKLEN_T)
    socklen_t sizebuf = sizeof(sockinfo);
#else
    int sizebuf = sizeof(sockinfo);
#endif

    int iErr;
    MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(
        getsockname(sock, reinterpret_cast<sockaddr*>(&sockinfo), &sizebuf), iErr);
    if (iErr == MACRO_SYSTEM_ERROR_RETURN)
    {
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to getsockname.");
        return 0;
    }
    return ntohs(sockinfo.sin_port);
#else
    static_cast<void>(sock);
    return -1;
#endif
}

//-----------------------------------------------------------------------------
void system_socket::CloseSocket(int socketdescriptor)
{
#ifndef XSIGMA_SOCKET_FAKE_API
    if (socketdescriptor < 0)
    {
        XSIGMA_THROW("Invalid descriptor.");
        return;
    }
    int iErr;
    MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(MACRO_CLOSE_SOCKET(socketdescriptor), iErr);
    if (iErr == MACRO_SYSTEM_ERROR_RETURN)
    {
        MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to close/closesocket.");
    }
#else
    static_cast<void>(socketdescriptor);
    return;
#endif
}

//-----------------------------------------------------------------------------
int system_socket::Send(const void* data, int length)
{
#ifndef XSIGMA_SOCKET_FAKE_API
    if (!this->GetConnected())
    {
        XSIGMA_THROW("Not connected.");
        return 0;
    }
    if (length == 0)
    {
        // nothing to send.
        return 1;
    }
    const char* buffer = reinterpret_cast<const char*>(data);
    int         total  = 0;
    do
    {
        int flags = 0;
        int nSent;
        MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(
            send(this->SocketDescriptor, buffer + total, length - total, flags), nSent);
        if (nSent == MACRO_SYSTEM_ERROR_RETURN)
        {
            MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to send.");
            return 0;
        }
        total += nSent;
    } while (total < length);

    return 1;
#else
    static_cast<void>(data);
    static_cast<void>(length);
    return 0;
#endif
}

//-----------------------------------------------------------------------------
int system_socket::Receive(void* data, int length, int readFully /*=1*/)
{
#ifndef XSIGMA_SOCKET_FAKE_API
    if (!this->GetConnected())
    {
        XSIGMA_THROW("Not connected.");
        return 0;
    }

#if defined(_WIN32) && !defined(__CYGWIN__)
    int tries = 0;
#endif

    char* buffer = reinterpret_cast<char*>(data);
    int   total  = 0;
    do
    {
        int nRecvd;
        MACRO_RESTART_INTERRUPTED_SYSTEM_CALL(
            recv(this->SocketDescriptor, buffer + total, length - total, 0), nRecvd);

        if (nRecvd == 0)
        {
            // peer shut down
            return 0;
        }

#if defined(_WIN32) && !defined(__CYGWIN__)
        if ((nRecvd == MACRO_SYSTEM_ERROR_RETURN) && (WSAGetLastError() == WSAENOBUFS))
        {
            // On long messages, Windows recv sometimes fails with WSAENOBUFS, but
            // will work if you try again.
            if ((tries++ < 1000))
            {
                Sleep(1);
                continue;
            }
            MACRO_SYSTEM_SOCKET_ERROR(MACRO_SYSTEM_ERROR, "Socket error in call to recv.");
            return 0;
        }
#endif

        total += nRecvd;
    } while (readFully && (total < length));

    return total;
#else
    static_cast<void>(data);
    static_cast<void>(length);
    static_cast<void>(readFully);
    return 0;
#endif
}
}  // namespace xsigma
